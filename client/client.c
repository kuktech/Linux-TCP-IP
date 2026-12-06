#include "client.h"

int Send_Option(int socket, int option)
{
    uint32_t data = htonl((uint32_t)option);

    if(Send_Data(socket, &data, sizeof(data)) == -1)
    {
        return 1;
    }
    return 0;
}

void Loading(const char *text, int sleep_count)
{
    printf("%s", text);
    fflush(stdout);

    sleep(sleep_count);

    printf("\r\033[2K");
    fflush(stdout);
}

int Make_Share_Files(void)
{
    DIR *dir;
    struct dirent *entry;
    int file_exists = 0;
    int choice;

    /* 공유 폴더 확인 */
    dir = opendir("./share");

    if (dir != NULL)
    {
        while ((entry = readdir(dir)) != NULL)
        {
            if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0)
            {
                file_exists = 1;
                break;
            }
        }

        closedir(dir);

        /* 공유 폴더에 파일이 존재하면 생성 과정 생략 */
        if (file_exists)
            return 0;
    }

    printf("Don't have share folder and file, Do you want to make them?\n");
    printf("1. yes   2. no\n");
    printf("Select : ");

    if (scanf("%d", &choice) != 1)
    {
        while (getchar() != '\n');
        return 1;
    }

    while (getchar() != '\n');

    if (choice == 2)
    {   
        printf("Cancel file list transmission.\n");
        return 1;
    }

    if (choice != 1)
    {
        printf("Invalid option.\n");
        return 1;
    }

    /* 공유 폴더 생성 */
    if (mkdir("./share", 0755) == -1 && errno != EEXIST)
    {
        perror("Share folder creation failed");
        return 1;
    }

    printf("Stop : please type exit\n");

    while (1)
    {
        char filename[256];
        char filepath[300];

        printf("file_name : ");

        if (fgets(filename, sizeof(filename), stdin) == NULL)
            return 1;

        filename[strcspn(filename, "\n")] = '\0';

        /* exit 입력 시 파일 생성 종료 */
        if (strcmp(filename, "exit") == 0)
            break;

        /* 빈 문자열 검사 */
        if (filename[0] == '\0')
        {
            printf("File name cannot be empty.\n");
            continue;
        }

        /* 경로 조작 및 공백 포함 파일명 방지 */
        if (strchr(filename, '/') != NULL ||
            strchr(filename, '\\') != NULL ||
            strcmp(filename, ".") == 0 ||
            strcmp(filename, "..") == 0 ||
            strpbrk(filename, " \t") != NULL)
        {
            printf("Invalid file name.\n");
            continue;
        }

        snprintf(filepath, sizeof(filepath), "./share/%s", filename);

        /* 기존 파일 덮어쓰기 방지 */
        FILE *fp = fopen(filepath, "wx");

        if (fp == NULL)
        {
            perror("File creation failed");
            continue;
        }

        fclose(fp);

        printf("File created: %s\n", filename);
    }

    return 0;
}

int Renewal_List_File()
{   
    if (Make_Share_Files() != 0)
    {
        return 1;
    }

	uint8_t i = 1;

    DIR *share = opendir("./share");
    if (share == 0) 
    {
        perror("Open share folder fail!\n");
        return 1;
    }
        
    FILE *fp = fopen("./file_list.txt", "w");
    if (fp == 0) {
        perror("Making list file error\n");
        return 1;
    }

    struct dirent *file_name;
    while((file_name = readdir(share)) != 0)
    {   
        if (!strcmp(file_name->d_name, ".") ||!strcmp(file_name->d_name, ".."))
        {
            continue;
        }
        else
        {
            fprintf(fp, "%d. %s\n", i, file_name->d_name);
            i++;
        }
    }
    fclose(fp);
    closedir(share);

    return 0;
}

int Get_Password(char *pw, size_t size)
{
    struct termios old_term, new_term;
    size_t i = 0;
    int ch;

    if (tcgetattr(STDIN_FILENO, &old_term) == -1)
        return 1;

    new_term = old_term;
    new_term.c_lflag &= ~(ECHO | ICANON);

    if (tcsetattr(STDIN_FILENO, TCSANOW, &new_term) == -1)
        return 1;

    while ((ch = getchar()) != '\n' && ch != EOF)
    {
        if (ch == 127 || ch == '\b')
        {
            if (i > 0)
            {
                i--;
                printf("\b \b");
                fflush(stdout);
            }
        }
        else if (i < size - 1 && ch >= 32 && ch <= 126)
        {
            pw[i++] = (char)ch;
            printf("*");
            fflush(stdout);
        }
    }

    pw[i] = '\0';

    tcsetattr(STDIN_FILENO, TCSANOW, &old_term);
    printf("\n");

    return 0;
}

int P2P_Send_File(int socket)
{
    char filename[P2P_FILENAME_SIZE] = {0};
    char filepath[600];

    uint32_t status;
    uint32_t network_size;

    int file_fd;
    struct stat file_info;

    char buffer[4096];
    ssize_t read_size;

    /* 요청 파일명 수신 */
    if (Receive_Data(socket, filename, sizeof(filename)) == -1)
        return 1;

    filename[sizeof(filename) - 1] = '\0';

    /* 요청 알림은 한 줄만 출력 */
    printf("[Request] File download requested.\n");
    fflush(stdout);

    /* 경로 조작 방지 */
    if (filename[0] == '\0' ||
        strchr(filename, '/') != NULL ||
        strchr(filename, '\\') != NULL ||
        strcmp(filename, ".") == 0 ||
        strcmp(filename, "..") == 0)
    {
        status = htonl(1);
        Send_Data(socket, &status, sizeof(status));
        return 1;
    }

    snprintf(filepath, sizeof(filepath), "./share/%s", filename);

    /* 심볼릭 링크를 따라가지 않고 파일 열기 */
    file_fd = open(filepath, O_RDONLY | O_NOFOLLOW);

    if (file_fd == -1)
    {
        status = htonl(1);
        Send_Data(socket, &status, sizeof(status));
        return 1;
    }

    if (fstat(file_fd, &file_info) == -1 ||
        !S_ISREG(file_info.st_mode) ||
        file_info.st_size < 0 ||
        (uint64_t)file_info.st_size > P2P_MAX_FILE_SIZE)
    {
        close(file_fd);

        status = htonl(1);
        Send_Data(socket, &status, sizeof(status));
        return 1;
    }

    /* 전송 성공 상태 */
    status = htonl(0);

    if (Send_Data(socket, &status, sizeof(status)) == -1)
    {
        close(file_fd);
        return 1;
    }

    /* 파일 크기 전송 */
    network_size = htonl((uint32_t)file_info.st_size);

    if (Send_Data(socket, &network_size, sizeof(network_size)) == -1)
    {
        close(file_fd);
        return 1;
    }

    /* 파일 데이터 전송 */
    while ((read_size = read(file_fd, buffer, sizeof(buffer))) > 0)
    {
        if (Send_Data(socket, buffer, (int)read_size) == -1)
        {
            close(file_fd);
            return 1;
        }
    }

    close(file_fd);

    return (read_size == 0) ? 0 : 1;
}

int P2P_Server(int port)
{
    int server_sock;
    int client_sock;

    struct sockaddr_in server_addr;
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);

    /* P2P 서버 소켓 생성 */
    server_sock = socket(AF_INET, SOCK_STREAM, 0);

    if (server_sock == -1)
    {
        perror("P2P socket");
        return 1;
    }

    /* 포트 재사용 허용 */
    int opt = 1;

    if (setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1)
    {
        perror("P2P setsockopt");
        close(server_sock);
        return 1;
    }

    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(port);

    /* bind */
    if (bind(server_sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1)
    {
        perror("P2P bind");
        close(server_sock);
        return 1;
    }

    /* listen */
    if (listen(server_sock, 5) == -1)
    {
        perror("P2P listen");
        close(server_sock);
        return 1;
    }
    printf("[Child] P2P server listening...\n");
    /* 접속 대기 */
    while (1)
    {   
        client_len = sizeof(client_addr);
        client_sock = accept(server_sock,(struct sockaddr *)&client_addr, &client_len);

        if (client_sock == -1)
        {
            if (errno == EINTR)
                continue;

            perror("P2P accept");
            break;
        }

        printf("\n[Child] P2P client connected: %s\n", inet_ntoa(client_addr.sin_addr));

        P2P_Send_File(client_sock);
        
        close(client_sock);
    }

    close(server_sock);
    return 1;
}


void Print_Full_List(const char *list_data)
{
    if (list_data == NULL)
        return;

    printf("\n========== Available Files ==========\n");
    printf("%s", list_data);
    printf("=====================================\n");
}

int Select_P2P_File(const char *list_data,
                    char *filename,
                    char *ip,
                    int *port)
{
    char *list_copy;
    char *save_ptr = NULL;
    char *line;

    int number;
    int selected;
    int found = 0;

    char owner[20];

    if (list_data == NULL || filename == NULL ||
        ip == NULL || port == NULL)
        return 1;

    printf("\nSelect file number : ");

    if (scanf("%d", &selected) != 1)
    {
        while (getchar() != '\n');
        return 1;
    }

    list_copy = malloc(strlen(list_data) + 1);

    if (list_copy == NULL)
        return 1;

    strcpy(list_copy, list_data);

    line = strtok_r(list_copy, "\n", &save_ptr);

    while (line != NULL)
    {
        if (sscanf(line, "%d %511s %19s %15s %d",
                   &number, filename, owner, ip, port) == 5)
        {
            if (number == selected)
            {
                found = 1;
                break;
            }
        }

        line = strtok_r(NULL, "\n", &save_ptr);
    }

    free(list_copy);

    if (!found)
    {
        printf("Invalid file number\n");
        return 1;
    }

    return 0;
}


int Connect_P2P(const char *ip, int port)
{
    int p2p_sock;
    struct sockaddr_in peer_addr;

    p2p_sock = socket(AF_INET, SOCK_STREAM, 0);

    if (p2p_sock == -1)
    {
        perror("P2P socket");
        return -1;
    }

    memset(&peer_addr, 0, sizeof(peer_addr));

    peer_addr.sin_family = AF_INET;
    peer_addr.sin_port = htons(port);

    if (inet_pton(AF_INET, ip, &peer_addr.sin_addr) != 1)
    {
        printf("Invalid IP address\n");
        close(p2p_sock);
        return -1;
    }

    if (connect(p2p_sock,
                (struct sockaddr *)&peer_addr,
                sizeof(peer_addr)) == -1)
    {
        perror("P2P connect");
        close(p2p_sock);
        return -1;
    }

    return p2p_sock;
}

int P2P_Download_File(int socket, const char *filename)
{
    uint32_t status;
    uint32_t network_size;
    uint32_t filesize;

    char request[P2P_FILENAME_SIZE] = {0};
    char buffer[4096];
    char filepath[600];

    uint32_t remaining;
    uint32_t received;

    FILE *fp;

    /* 파일명 길이 검사 */
    if (filename == NULL ||
        strlen(filename) == 0 ||
        strlen(filename) >= sizeof(request) ||
        strchr(filename, '/') != NULL ||
        strchr(filename, '\\') != NULL ||
        strcmp(filename, ".") == 0 ||
        strcmp(filename, "..") == 0)
    {
        return 1;
    }

    /* 파일명 고정 길이 전송 */
    strncpy(request, filename, sizeof(request) - 1);

    if (Send_Data(socket, request, sizeof(request)) == -1)
        return 1;

    /* 제공자의 응답 상태 수신 */
    if (Receive_Data(socket, &status, sizeof(status)) == -1)
        return 1;

    status = ntohl(status);

    if (status != 0)
        return 1;

    /* 파일 크기 수신 */
    if (Receive_Data(socket, &network_size, sizeof(network_size)) == -1)
        return 1;

    filesize = ntohl(network_size);

    if (filesize > P2P_MAX_FILE_SIZE)
        return 1;

    /* 다운로드 폴더 생성 */
    if (mkdir("./downloads", 0755) == -1 && errno != EEXIST)
        return 1;

    snprintf(filepath, sizeof(filepath), "./downloads/%s", filename);

    /* 파일 저장 */
    fp = fopen(filepath, "wb");

    if (fp == NULL)
        return 1;

    remaining = filesize;

    while (remaining > 0)
    {
        received = (remaining > sizeof(buffer))
                 ? sizeof(buffer)
                 : remaining;

        if (Receive_Data(socket, buffer, (int)received) == -1)
        {
            fclose(fp);
            remove(filepath);
            return 1;
        }

        if (fwrite(buffer, 1, received, fp) != received)
        {
            fclose(fp);
            remove(filepath);
            return 1;
        }

        remaining -= received;
    }

    if (fclose(fp) != 0)
    {
        remove(filepath);
        return 1;
    }

    return 0;
}