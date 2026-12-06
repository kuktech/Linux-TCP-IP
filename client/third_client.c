#include "client.h"

#define SERV_IP "172.28.31.137"
#define SERV_PORT 4465
#define P2P_port 4466

static void Stop_P2P_Child(pid_t pid)
{
    if (pid <= 0)
        return;

    /* P2P 자식 프로세스 종료 요청 */
    if (kill(pid, SIGTERM) == -1 && errno != ESRCH)
    {
        perror("P2P child kill");
    }

    /* 자식 프로세스 종료 대기 및 회수 */
    while (waitpid(pid, NULL, 0) == -1)
    {
        if (errno == EINTR)
            continue;

        if (errno != ECHILD)
            perror("P2P child wait");

        break;
    }
}

int main()
{
	int sockfd;
	struct sockaddr_in dest_addr;
	char msg1[512];
	char msg2[50] = {0};

	char id[20];
	char pw[20];

    int p2p_port = 0;
    uint32_t network_port;

    pid_t p2p_pid = -1;

	sockfd = socket(AF_INET, SOCK_STREAM, 0);

	if(sockfd == -1)
	{
		perror("Client-socket() error lol!");
		exit(1);
	}
	else printf("Client-socket() sockfd is Ok...\n");

	dest_addr.sin_family = AF_INET;

	dest_addr.sin_port = htons(SERV_PORT);
	dest_addr.sin_addr.s_addr = inet_addr(SERV_IP);

	memset(&(dest_addr.sin_zero),0,8);

	if(connect(sockfd, (struct sockaddr*)&dest_addr, sizeof(struct sockaddr)) == -1){
		perror("Client-connect() error lol");
		exit(1);
	}
	else printf("Client-connect() is Ok...\n\n");



	
    if (Receive_Data(sockfd, msg1, sizeof(INIT_MSG)) == -1)
    {
        perror("Receive initial message");
        close(sockfd);
        return 1;
    }
    int request;
    printf("%s", msg1);
    scanf("%d", &request);
    if (Send_Option(sockfd, request) != 0)
    {
        printf("Send login request fail\n");
        close(sockfd);
        return 1;
    }

    if (request == LOG_IN)
    {
       do
        {
            memset(msg2, 0, sizeof(msg2));

            printf("ID : ");
            scanf("%19s", id);

            printf("PW : ");
            scanf("%19s", pw);

            if (Send_Data(sockfd, id, sizeof(id)) == -1 ||
                Send_Data(sockfd, pw, sizeof(pw)) == -1)
            {
                printf("Send login information fail\n");
                close(sockfd);
                return 1;
            }

            Loading("Log in to server...", 2);

            if (Receive_Data(sockfd, msg2, sizeof(msg2)) == -1)
            {
                printf("Receive login result fail\n");
                close(sockfd);
                return 1;
            }

            printf("%s\n", msg2);

            if (strcmp(msg2, FAIL_MSG) == 0)
            {
                printf("Please Type again\n");
                continue;
            }
            /* 서버에서 할당한 P2P 포트 수신 */
            if (Receive_Data(sockfd, &network_port, sizeof(network_port)) == -1)
            {
                printf("Receive P2P port failed\n");
                close(sockfd);
                return 1;
            }
            p2p_port = (int)ntohl(network_port);
            printf("Assigned P2P Port: %d\n", p2p_port);
            break;
        } while (1);

        Loading("connect to server...",4);

        p2p_pid = fork();

        if (p2p_pid == 0)
        {
            /* Child Process */

            close(sockfd);

            P2P_Server(p2p_port);

            _exit(1);
        }
        else if (p2p_pid > 0)
        {   
            int select = 0;
            char menu_msg[sizeof(MENU_MSG)];
            do
            {   
                Loading("\n", 2);
                if (Receive_Data(sockfd, menu_msg, sizeof(MENU_MSG) - 1) == -1)
                {
                    printf("Receive menu fail\n");
                    break;
                }
                menu_msg[sizeof(MENU_MSG) - 1] = '\0';
                printf("%s", menu_msg);
                scanf("%d", &select);

                Loading("Sending to Server....", 3);

                if(Send_Option(sockfd, select) != 0)
                {
                    printf("Sending option fail, try again\n");
                    continue;
                }

                if(select == SEND_FILE_LIST)
                {
                    if(Renewal_List_File() != 0)
                    {
                        if (Send_Option(sockfd, 0) != 0)
                        {
                            printf("Send cancel option failed\n");
                            break;
                        }
                        printf("\nMaking file list fail\n");
                    }
                    else
                    {
                        if (Send_Option(sockfd, 1) != 0)
                        {
                            printf("Send file list option failed\n");
                            break;
                        }
                        Loading("Making file list...", 3);
                        printf("\nMaking file list Success\n\n");

                        Loading("Sending file list...", 2);
                        if(Send_List_File(sockfd, CLIENT_LIST) != 0)
                        {
                            printf("\nSending file list Fail\n");
                        }
                        else
                        {
                            printf("\nSending file list Success\n");
                            
                        }
                    }
                    Loading("Return to option...", 3);
                }
                
                else if(select == DOWNLOAD_FILE)
                {
                    uint32_t network_size;
                    uint32_t list_size;
                    char *list_data = NULL;

                    char filename[512];
                    char peer_ip[INET_ADDRSTRLEN];
                    int peer_port;

                    /* 1. 서버가 전송한 리스트 크기 수신 */
                    if (Receive_Data(sockfd, &network_size, sizeof(network_size)) == -1)
                    {
                        printf("Receive list size failed\n");
                    }
                    else
                    {
                        list_size = ntohl(network_size);

                        /* 서버 공유메모리 크기와 동일한 12MB 제한 */
                        if (list_size > 12U * 1024U * 1024U)
                        {
                            printf("Full list size exceeds limit\n");
                        }
                        else
                        {
                            /* 2. 수신 데이터를 저장할 메모리 할당 */
                            list_data = malloc((size_t)list_size + 1);

                            if (list_data == NULL)
                            {
                                perror("Allocate full list");
                            }
                            else
                            {
                                /* 3. 리스트 데이터 직접 수신 */
                                if (Receive_Data(sockfd, list_data, (int)list_size) == -1)
                                {
                                    printf("Receive full list failed\n");
                                }
                                else
                                {
                                    list_data[list_size] = '\0';

                                    printf("\nReceive full list Success\n");

                                    /* 4. 메모리 버퍼 출력 */
                                    Print_Full_List(list_data);

                                    /* 5. 메모리 버퍼에서 파일 선택 */
                                    if (Select_P2P_File(list_data,
                                                        filename,
                                                        peer_ip,
                                                        &peer_port) == 0)
                                    {
                                        int p2p_sock = Connect_P2P(peer_ip, peer_port);

                                        if (p2p_sock != -1)
                                        {
                                            printf("Connected to file provider\n");

                                            if (P2P_Download_File(p2p_sock, filename) == 0)
                                            {
                                                Loading("Downloading...", 2);
                                                printf("Download success!\n");
                                            }
                                            else
                                            {
                                                printf("Download failed!\n");
                                            }

                                            close(p2p_sock);
                                        }
                                    }
                                }

                                free(list_data);
                            }
                        }
                    }

                    Loading("Return to option...", 3);
                }

                else if(select == LOG_OUT)
                {   
                    Stop_P2P_Child(p2p_pid);
                    close(sockfd);
                    return 0;
                }
            }while(1);
            Stop_P2P_Child(p2p_pid);
            close(sockfd);
            return 1;
        }
        else
        {
            perror("fork");
            close(sockfd);
            return 1;
        }
    }
    else if (request == CREATE_ACCOUNT)
    {
        printf("\n========== Create Account ==========\n");

        printf("ID : ");
        if (scanf("%19s", id) != 1)
        {
            close(sockfd);
            return 1;
        }
        
        while (getchar() != '\n');

        printf("PW : ");
        if (Get_Password(pw, sizeof(pw)) != 0)
        {
            printf("Password input fail\n");
            close(sockfd);
            return 1;
        }

        if (Send_Data(sockfd, id, sizeof(id)) == -1 || Send_Data(sockfd, pw, sizeof(pw)) == -1)
        {
            printf("Send account information fail\n");
            close(sockfd);
            return 1;
        }

        memset(msg2, 0, sizeof(msg2));

        if (Receive_Data(sockfd, msg2, sizeof(msg2)) == -1)
        {
            printf("Receive account result fail\n");
            close(sockfd);
            return 1;
        }

        printf("\n%s\n", msg2);

        close(sockfd);
        return 0;
    }
    else
    {
        printf("Invalid option\n");
        close(sockfd);
        return 1;
    }
	return 0;
}
