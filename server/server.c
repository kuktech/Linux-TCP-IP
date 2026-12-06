#include "server.h"

int shm_id = -1;
int sem_id = -1;
Shared_List *shared_list = (void *)-1;

/* System V Semaphore 초기화용 union */
union semun
{
    int val;
    struct semid_ds *buf;
    unsigned short *array;
};

int Receive_Option(int socket)
{
    uint32_t option;

    if(Receive_Data(socket, &option, sizeof(option)) == -1)
    {
        return -1;
    }
    return (int)ntohl(option);
}

int Private_Files_Init(void)
{
    const char *dir = "./private";
    const char *files[] = {"./private/accounts.db", "./private/clients.db"};

    struct stat st;
    FILE *fp;
    
    /* client_files 디렉터리 생성 */
    if (mkdir(CLIENT_LIST_DIR, 0755) == -1)
    {
        if (errno != EEXIST)
        {
            perror("Create client_files directory");
            return 1;
        }

        if (stat(CLIENT_LIST_DIR, &st) == -1 || !S_ISDIR(st.st_mode))
        {
            printf("client_files is not a directory\n");
            return 1;
        }
    }
    /* 1. private 디렉터리 생성 */
    if (mkdir(dir, 0700) == -1)
    {
        if (errno != EEXIST)
        {
            perror("Create private directory");
            return 1;
        }

        /* 이미 존재하더라도 디렉터리인지 확인 */
        if (stat(dir, &st) == -1 || !S_ISDIR(st.st_mode))
        {
            printf("private is not a directory\n");
            return 1;
        }
    }

    /* 디렉터리 접근 권한 설정 */
    if (chmod(dir, 0700) == -1)
    {
        perror("Set private directory permission");
        return 1;
    }

    /* 2. 계정 파일 및 클라이언트 파일 생성 */
    for (int i = 0; i < 2; i++)
    {
        fp = fopen(files[i], "a");

        if (fp == NULL)
        {
            perror("Create private file");
            return 1;
        }

        fclose(fp);

        /* 파일 접근 권한 설정 */
        if (chmod(files[i], 0600) == -1)
        {
            perror("Set file permission");
            return 1;
        }
    }

    printf("Private files initialized successfully\n");

    return 0;
}


int Write_Full_Lists(void)
{
    char id[20];
    char ip[INET_ADDRSTRLEN];
    int port;
    char path[128];
    char line[1024];
    char *temporary = NULL;
    size_t used = 0;
    int number = 1;
    int result = 1;
    FILE *db = NULL;

    if (shared_list == NULL || shared_list == (void *)-1)
    {
        fprintf(stderr, "Shared list is not initialized\n");
        return 1;
    }

    temporary = malloc(SHARED_LIST_SIZE);
    if (temporary == NULL)
    {
        perror("Allocate temporary full list");
        return 1;
    }

    db = fopen("./private/clients.db", "r");
    if (db == NULL)
    {
        perror("Open clients.db");
        goto cleanup;
    }

    while (fscanf(db, "%19s %15s %d", id, ip, &port) == 3)
    {
        int path_len = snprintf(path, sizeof(path), "./client_files/%s.txt", id);
        if (path_len < 0 || (size_t)path_len >= sizeof(path))
            continue;

        FILE *fp = fopen(path, "r");
        if (fp == NULL)
            continue;

        while (fgets(line, sizeof(line), fp) != NULL)
        {
            int original_num;
            char filename[512];
            int written;

            if (sscanf(line, "%d. %511s",
                       &original_num, filename) != 2)
                continue;

            if (used >= SHARED_LIST_SIZE)
            {
                fprintf(stderr, "Shared list buffer is full\n");
                fclose(fp);
                goto cleanup;
            }

            written = snprintf(temporary + used,SHARED_LIST_SIZE - used,"%-2d %-15s %-10s %-15s %-5d\n",number, filename, id, ip, port);

            if (written < 0 ||
                (size_t)written >= SHARED_LIST_SIZE - used)
            {
                fprintf(stderr, "Shared list buffer is full\n");
                fclose(fp);
                goto cleanup;
            }

            used += (size_t)written;
            number++;
        }

        if (ferror(fp))
        {
            perror("Read client file list");
            fclose(fp);
            goto cleanup;
        }

        fclose(fp);
    }

    if (ferror(db))
    {
        perror("Read clients.db");
        goto cleanup;
    }

    temporary[used] = '\0';
    memcpy(shared_list->buffer, temporary, used + 1);
    shared_list->length = used;
    result = 0;

    printf("Full file lists generated in shared memory\n");

cleanup:
    if (db != NULL)
        fclose(db);

    free(temporary);
    return result;
}

int Create_Account(int client_fd)
{
    char id[20] = {0};
    char pw[20] = {0};
    char saved_id[20];
    char saved_pw[20];
    char result[50] = {0};

    // 1. 클라이언트로부터 ID와 PW 수신
    if (Receive_Data(client_fd, id, sizeof(id)) == -1 ||
        Receive_Data(client_fd, pw, sizeof(pw)) == -1)
    {
        printf("Receive account information fail\n");
        return 1;
    }

    id[sizeof(id) - 1] = '\0';
    pw[sizeof(pw) - 1] = '\0';

    // 2. 입력값 확인
    if (id[0] == '\0' || pw[0] == '\0')
    {
        snprintf(result, sizeof(result), "Invalid account information");
        Send_Data(client_fd, result, sizeof(result));
        return 1;
    }

    FILE *fp = fopen("./private/accounts.db", "a+");

    if (fp == NULL)
    {
        perror("Open accounts.db");
        return 1;
    }

    rewind(fp);

    while (fscanf(fp, "%19s %19s", saved_id, saved_pw) == 2)
    {
        if (strcmp(id, saved_id) == 0)
        {
            fclose(fp);

            snprintf(result, sizeof(result), "ID already exists");
            Send_Data(client_fd, result, sizeof(result));
            return 1;
        }
    }

    // 4. 계정 정보 저장
    if (fprintf(fp, "%s %s\n", id, pw) < 0)
    {
        perror("Write account information");
        fclose(fp);
        return 1;
    }

    fclose(fp);

    snprintf(result, sizeof(result), "Account creation success");
    Send_Data(client_fd, result, sizeof(result));

    printf("New account created: %s\n", id);

    return 0;
}

int Check_Account(const char *id, const char *pw)
{
    char saved_id[20];
    char saved_pw[20];

    FILE *fp = fopen("./private/accounts.db", "r");

    if (fp == NULL)
    {
        perror("Open accounts.db");
        return -1;
    }

    while (fscanf(fp, "%19s %19s", saved_id, saved_pw) == 2)
    {
        if (strcmp(id, saved_id) == 0 &&
            strcmp(pw, saved_pw) == 0)
        {
            fclose(fp);
            return 1;
        }
    }

    fclose(fp);
    return 0;
}
int Update_Client_List_File(
    const char *id,
    const char *data,
    uint32_t size
)
{
    char filepath[128];
    char temp_path[160];

    int fd;
    FILE *fp;
    int failed = 0;

    if (id == NULL || data == NULL)
        return 1;

    /* 경로 조작 방지 */
    if (id[0] == '\0' ||
        strchr(id, '/') != NULL ||
        strchr(id, '\\') != NULL ||
        strcmp(id, ".") == 0 ||
        strcmp(id, "..") == 0)
    {
        return 1;
    }

    snprintf(filepath, sizeof(filepath),
             "%s/%s.txt", CLIENT_LIST_DIR, id);

    snprintf(temp_path, sizeof(temp_path),
             "%s/%s.tmp.XXXXXX", CLIENT_LIST_DIR, id);

    fd = mkstemp(temp_path);

    if (fd == -1)
    {
        perror("Create temporary list file");
        return 1;
    }

    if (fchmod(fd, 0600) == -1)
    {
        perror("Set temporary file permission");
        close(fd);
        unlink(temp_path);
        return 1;
    }

    fp = fdopen(fd, "wb");

    if (fp == NULL)
    {
        perror("Open temporary list stream");
        close(fd);
        unlink(temp_path);
        return 1;
    }

    if (fwrite(data, 1, size, fp) != size)
    {
        perror("Write temporary list file");
        failed = 1;
    }

    if (!failed && fflush(fp) == EOF)
    {
        perror("Flush temporary list file");
        failed = 1;
    }

    if (!failed && fsync(fileno(fp)) == -1)
    {
        perror("Sync temporary list file");
        failed = 1;
    }

    if (fclose(fp) == EOF)
    {
        perror("Close temporary list file");
        failed = 1;
    }

    if (failed)
    {
        unlink(temp_path);
        return 1;
    }

    if (rename(temp_path, filepath) == -1)
    {
        perror("Replace client list file");
        unlink(temp_path);
        return 1;
    }

    return 0;
}

int Update_Client_Info(const char *id, const char *ip)
{
    char temp_file[] = "./private/clients.tmp";
    char saved_id[20];
    char saved_ip[INET_ADDRSTRLEN];
    int updated = 0;

    FILE *lock_fp = fopen("./private/clients.lock", "a");
    if (lock_fp == NULL)
    {
        perror("Open clients lock");
        return 1;
    }

    if (flock(fileno(lock_fp), LOCK_EX) == -1)
    {
        perror("Lock clients.db");
        fclose(lock_fp);
        return 1;
    }

    FILE *src = fopen("./private/clients.db", "r");
    FILE *dst = fopen(temp_file, "w");

    if (dst == NULL)
    {
        perror("Open clients.tmp");
        if (src != NULL) fclose(src);
        flock(fileno(lock_fp), LOCK_UN);
        fclose(lock_fp);
        return 1;
    }

    if (src != NULL)
    {
        while (fscanf(src, "%19s %15s", saved_id, saved_ip) == 2)
        {
            if (strcmp(id, saved_id) == 0)
            {
                fprintf(dst, "%s %s\n", id, ip);
                updated = 1;
            }
            else
            {
                fprintf(dst, "%s %s\n",
                        saved_id, saved_ip);
            }
        }
        fclose(src);
    }

    if (!updated)
    {
        fprintf(dst, "%s %s\n", id, ip);
    }

    fclose(dst);

    if (rename(temp_file, "./private/clients.db") == -1)
    {
        perror("Update clients.db");
        remove(temp_file);
        flock(fileno(lock_fp), LOCK_UN);
        fclose(lock_fp);
        return 1;
    }

    chmod("./private/clients.db", 0600);

    flock(fileno(lock_fp), LOCK_UN);
    fclose(lock_fp);

    printf("Client information updated: %s %s\n", id, ip);

    return 0;
}


int Register_Client_Info(const char *id, const char *ip, int *p2p_port)
{
    char temp_file[] = "./private/clients.tmp";
    char saved_id[20];
    char saved_ip[INET_ADDRSTRLEN];
    int saved_port;

    int port_used[P2P_PORT_MAX - P2P_PORT_MIN + 1] = {0};
    int assigned_port = -1;

    FILE *lock_fp = NULL;
    FILE *src = NULL;
    FILE *dst = NULL;

    char line[256];

    if (id == NULL || ip == NULL || p2p_port == NULL)
        return 1;

    lock_fp = fopen("./private/clients.lock", "a");
    if (lock_fp == NULL)
    {
        perror("Open clients lock");
        return 1;
    }

    /* 동시 로그인으로 인한 중복 포트 할당 방지 */
    if (flock(fileno(lock_fp), LOCK_EX) == -1)
    {
        perror("Lock clients.db");
        fclose(lock_fp);
        return 1;
    }

    src = fopen("./private/clients.db", "r");
    if (src == NULL)
    {
        perror("Open clients.db");
        goto ERROR;
    }

    /* 현재 사용 중인 포트 확인 */
    while (fgets(line, sizeof(line), src) != NULL)
    {
        int fields = sscanf(line, "%19s %15s %d",
                            saved_id, saved_ip, &saved_port);

        if (fields < 2)
            continue;

        /* 이미 로그인한 ID라면 중복 로그인 거부 */
        if (strcmp(id, saved_id) == 0)
        {
            printf("Client already logged in: %s\n", id);
            goto ERROR;
        }

        if (fields == 3 && saved_port >= P2P_PORT_MIN && saved_port <= P2P_PORT_MAX && saved_port != SERV_PORT)
        {
            port_used[saved_port - P2P_PORT_MIN] = 1;
        }
    }

    fclose(src);
    src = NULL;

    /* 사용 가능한 가장 낮은 포트 탐색 */
    for (int port = P2P_PORT_MIN; port <= P2P_PORT_MAX; port++)
    {
        if (port == SERV_PORT)
            continue;

        if (port_used[port - P2P_PORT_MIN] == 0)
        {
            assigned_port = port;
            break;
        }
    }

    if (assigned_port == -1)
    {
        printf("No available P2P port\n");
        goto ERROR;
    }

    /* 임시 파일에 기존 정보와 신규 정보 기록 */
    src = fopen("./private/clients.db", "r");
    dst = fopen(temp_file, "w");

    if (dst == NULL)
    {
        perror("Open clients.tmp");
        goto ERROR;
    }

    if (src != NULL)
    {
        while (fgets(line, sizeof(line), src) != NULL)
        {
            if (fputs(line, dst) == EOF)
            {
                perror("Write clients.tmp");
                goto ERROR;
            }
        }

        fclose(src);
        src = NULL;
    }

    if (fprintf(dst, "%s %s %d\n",
                id, ip, assigned_port) < 0)
    {
        perror("Write client information");
        goto ERROR;
    }

    if (fclose(dst) != 0)
    {
        dst = NULL;
        perror("Close clients.tmp");
        goto ERROR;
    }
    dst = NULL;

    /* DB 교체 */
    if (rename(temp_file, "./private/clients.db") == -1)
    {
        perror("Update clients.db");
        goto ERROR;
    }

    chmod("./private/clients.db", 0600);

    *p2p_port = assigned_port;

    printf("Client registered: %s %s P2P_PORT=%d\n", id, ip, assigned_port);

    flock(fileno(lock_fp), LOCK_UN);
    fclose(lock_fp);

    return 0;

    ERROR:
    if (src != NULL)
        fclose(src);

    if (dst != NULL)
        fclose(dst);

    remove(temp_file);

    flock(fileno(lock_fp), LOCK_UN);
    fclose(lock_fp);

    return 1;
}


int Remove_Client_Info(const char *id)
{
    FILE *lock_fp = NULL;
    FILE *src = NULL;
    FILE *dst = NULL;

    char line[256];
    char saved_id[20];

    const char *db_file = "./private/clients.db";
    const char *temp_file = "./private/clients.tmp";

    int removed = 0;

    if (id == NULL)
        return 1;

    lock_fp = fopen("./private/clients.lock", "a");
    if (lock_fp == NULL)
    {
        perror("Open clients lock");
        return 1;
    }

    if (flock(fileno(lock_fp), LOCK_EX) == -1)
    {
        perror("Lock clients.db");
        fclose(lock_fp);
        return 1;
    }

    src = fopen(db_file, "r");
    if (src == NULL)
    {
        perror("Open clients.db");
        goto ERROR;
    }

    dst = fopen(temp_file, "w");
    if (dst == NULL)
    {
        perror("Open clients.tmp");
        goto ERROR;
    }

    while (fgets(line, sizeof(line), src) != NULL)
    {
        if (sscanf(line, "%19s", saved_id) != 1)
            continue;

        if (strcmp(saved_id, id) == 0)
        {
            removed = 1;
            continue;
        }

        if (fputs(line, dst) == EOF)
        {
            perror("Write clients.tmp");
            goto ERROR;
        }
    }

    if (ferror(src))
    {
        perror("Read clients.db");
        goto ERROR;
    }

    if (fclose(src) != 0)
    {
        src = NULL;
        perror("Close clients.db");
        goto ERROR;
    }
    src = NULL;

    if (fclose(dst) != 0)
    {
        dst = NULL;
        perror("Close clients.tmp");
        goto ERROR;
    }
    dst = NULL;

    if (rename(temp_file, db_file) == -1)
    {
        perror("Replace clients.db");
        goto ERROR;
    }

    chmod(db_file, 0600);

    if (removed)
        ;
    else
        printf("Client not found in DB: %s\n", id);

    flock(fileno(lock_fp), LOCK_UN);
    fclose(lock_fp);

    return 0;

    ERROR:
    if (src != NULL)
        fclose(src);

    if (dst != NULL)
        fclose(dst);

    remove(temp_file);

    flock(fileno(lock_fp), LOCK_UN);
    fclose(lock_fp);

    return 1;
}
int Semaphore_P(void)
{
    struct sembuf operation;

    if (sem_id == -1)
        return 1;

    operation.sem_num = 0;
    operation.sem_op = -1;
    operation.sem_flg = SEM_UNDO;

    while (semop(sem_id, &operation, 1) == -1)
    {
        if (errno == EINTR)
            continue;

        perror("Semaphore P");
        return 1;
    }

    return 0;
}


int Semaphore_V(void)
{
    struct sembuf operation;

    if (sem_id == -1)
        return 1;

    operation.sem_num = 0;
    operation.sem_op = 1;
    operation.sem_flg = SEM_UNDO;

    while (semop(sem_id, &operation, 1) == -1)
    {
        if (errno == EINTR)
            continue;

        perror("Semaphore V");
        return 1;
    }

    return 0;
}

int Init_IPC(void)
{
    union semun sem_arg;

    /* 1. 공유메모리 생성 */
    shm_id = shmget(IPC_PRIVATE,
                    sizeof(Shared_List),
                    IPC_CREAT | 0600);

    if (shm_id == -1)
    {
        perror("shmget");
        return -1;
    }

    /* 2. 공유메모리 연결 */
    shared_list = (Shared_List *)shmat(shm_id, NULL, 0);

    if (shared_list == (void *)-1)
    {
        perror("shmat");
        shmctl(shm_id, IPC_RMID, NULL);
        shm_id = -1;
        return -1;
    }

    /* 3. 공유메모리 초기화 */
    shared_list->length = 0;
    memset(shared_list->buffer, 0, sizeof(shared_list->buffer));

    /* 4. 세마포어 생성 */
    sem_id = semget(IPC_PRIVATE, 1, IPC_CREAT | 0600);

    if (sem_id == -1)
    {
        perror("semget");
        shmdt(shared_list);
        shmctl(shm_id, IPC_RMID, NULL);

        shared_list = (void *)-1;
        shm_id = -1;

        return -1;
    }

    /* 5. 세마포어 초기값 설정 */
    sem_arg.val = 1;

    if (semctl(sem_id, 0, SETVAL, sem_arg) == -1)
    {
        perror("semctl SETVAL");

        semctl(sem_id, 0, IPC_RMID);
        shmdt(shared_list);
        shmctl(shm_id, IPC_RMID, NULL);

        shared_list = (void *)-1;
        shm_id = -1;
        sem_id = -1;

        return -1;
    }

    printf("Shared memory initialized: ID=%d\n", shm_id);
    printf("Semaphore initialized: ID=%d\n", sem_id);

    return 0;
}

/* IPC 자원 정리 */
void Cleanup_IPC(void)
{
    if (shared_list != (void *)-1)
    {
        shmdt(shared_list);
        shared_list = (void *)-1;
    }

    if (shm_id != -1)
    {
        shmctl(shm_id, IPC_RMID, NULL);
        shm_id = -1;
    }

    if (sem_id != -1)
    {
        semctl(sem_id, 0, IPC_RMID);
        sem_id = -1;
    }

    printf("IPC resources cleaned up\n");
}
