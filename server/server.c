#include "server.h"
int Receive_Data(int socket, void *data, int len);

int Receive_Option(int socket)
{
    uint32_t option;

    if(Receive_Data(socket, &option, sizeof(option)) == -1)
    {
        return -1;
    }
    return (int)ntohl(option);
}



int Write_List_File(const char *client_id, const char *data, uint32_t size)
{
    char filename[128];

    // 클라이언트 전용 디렉터리 생성
    if (mkdir("./client_files", 0755) == -1 && errno != EEXIST)
    {
        perror("Create client_files directory");
        return 1;
    }

    // 파일 경로 생성
    if (snprintf(filename, sizeof(filename), "./client_files/%s.txt", client_id) >= sizeof(filename))
    {
        return 1;
    }

    FILE *fp = fopen(filename, "wb");

    if (fp == NULL)
    {
        perror("Open client list file");
        return 1;
    }

    // 수신한 데이터 저장
    if (fwrite(data, 1, size, fp) != size)
    {
        perror("Write client list file");
        fclose(fp);
        return 1;
    }

    fclose(fp);

    return 0;
}

int Private_Files_Init(void)
{
    const char *dir = "./private";
    const char *files[] = {
        "./private/accounts.db",
        "./private/clients.db"
    };

    struct stat st;
    FILE *fp;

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
    unsigned int port;

    char path[128];
    char line[1024];

    FILE *db = fopen("./private/clients.db", "r");
    if (db == NULL)
    {
        perror("Open clients.db");
        return 1;
    }

    FILE *server_list = fopen("./private/full_list.txt", "w");
    FILE *client_list = fopen("./private/client_full_list.txt", "w");

    if (server_list == NULL || client_list == NULL)
    {
        perror("Create full list");
        if (server_list != NULL) fclose(server_list);
        if (client_list != NULL) fclose(client_list);
        fclose(db);
        return 1;
    }

    while (fscanf(db, "%19s %15s %u", id, ip, &port) == 3)
    {
        /* 서버 내부용: ID + IP + PORT */
        fprintf(server_list, "%s %s %u\n", id, ip, port);

        /* 클라이언트 전송용: ID만 */
        fprintf(client_list, "%s\n", id);

        if (snprintf(path, sizeof(path),"./client_files/%s.txt", id) >= sizeof(path))
        {
            continue;
        }

        FILE *fp = fopen(path, "r");

        if (fp == NULL)
        {
            continue;
        }

        while (fgets(line, sizeof(line), fp) != NULL)
        {
            fputs(line, server_list);
            fputs(line, client_list);
        }

        fclose(fp);

        fprintf(server_list, "\n");
        fprintf(client_list, "\n");
    }

    fclose(db);
    fclose(server_list);
    fclose(client_list);

    printf("Full file lists generated successfully\n");

    return 0;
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

int Update_Client_Info(const char *id, const char *ip, unsigned int port)
{
    char temp_file[] = "./private/clients.tmp";
    char saved_id[20];
    char saved_ip[INET_ADDRSTRLEN];
    unsigned int saved_port;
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
        while (fscanf(src, "%19s %15s %u",
                      saved_id, saved_ip, &saved_port) == 3)
        {
            if (strcmp(id, saved_id) == 0)
            {
                fprintf(dst, "%s %s %u\n", id, ip, port);
                updated = 1;
            }
            else
            {
                fprintf(dst, "%s %s %u\n",
                        saved_id, saved_ip, saved_port);
            }
        }
        fclose(src);
    }

    if (!updated)
    {
        fprintf(dst, "%s %s %u\n", id, ip, port);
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

    printf("Client information updated: %s %s %u\n",
           id, ip, port);

    return 0;
}