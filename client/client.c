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

    printf("[Child] P2P bind success (Port: %d)\n", port);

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
        printf("child pid OK\n");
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

        /* 현재 단계에서는 접속 확인 후 종료 */
        
        close(client_sock);
    }

    close(server_sock);
    return 1;
}

void Print_Full_List(void)
{
    FILE *fp = fopen(CLIENT_FULL_LIST, "r");
    char line[1024];

    if (fp == NULL)
    {
        perror("Open full_list.txt");
        return;
    }

    printf("\n========== Available Files ==========\n");

    while (fgets(line, sizeof(line), fp) != NULL)
    {
        printf("%s", line);
    }

    printf("=====================================\n");

    fclose(fp);
}

int Select_P2P_File(char *filename, char *ip, int *port)
{
    FILE *fp;
    char line[1024];

    int number;
    int selected;
    int found = 0;

    char owner[20];

    printf("\nSelect file number : ");

    if (scanf("%d", &selected) != 1)
    {
        while (getchar() != '\n');
        return 1;
    }

    fp = fopen(CLIENT_FULL_LIST, "r");

    if (fp == NULL)
    {
        perror("Open full_list.txt");
        return 1;
    }

    while (fgets(line, sizeof(line), fp) != NULL)
    {
        if (sscanf(line, "%d %511s %19s %15s %d",
                   &number, filename, owner, ip, port) != 5)
        {
            continue;
        }

        if (number == selected)
        {
            found = 1;
            break;
        }
    }

    fclose(fp);

    if (!found)
    {
        printf("Invalid file number\n");
        return 1;
    }

    printf("\nSelected File Information\n");
    printf("Filename : %s\n", filename);
    printf("Owner    : %s\n", owner);
    printf("IP       : %s\n", ip);
    printf("Port     : %d\n", *port);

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

    printf("P2P connection success: %s:%d\n", ip, port);

    return p2p_sock;
}