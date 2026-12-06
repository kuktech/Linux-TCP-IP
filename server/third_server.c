#include "server.h"

int main()
{
	int sockfd, new_fd;
	struct sockaddr_in my_addr;
	struct sockaddr_in their_addr;
	unsigned int sin_size;
	
	char id[20];
	char pw[20];
	char succ_msg[50] = {0};
	char fail_msg[50] = {0};

	int val = 1;
	pid_t pid;
	int registered = 0;
	if (Private_Files_Init() != 0)
    {
        printf("Private initialization failed\n");
        return 1;
    }

	if (Init_IPC() != 0)
	{	
		printf("IPC initialization failed\n");
		return 1;
	}

	if (Write_Full_Lists() != 0) {
    	printf("FULL Lists initialization failed\n");
		return 1;
	}

    sockfd = socket(AF_INET, SOCK_STREAM, 0);
	if(sockfd == -1)
	{
		perror("Server-socket() error lol!");
		exit(1);
	}
	else printf("Server-socket() sockfd is OK..\n");
	
	my_addr.sin_family = AF_INET;
	my_addr.sin_port = htons(SERV_PORT);
	my_addr.sin_addr.s_addr = INADDR_ANY;
	memset(&(my_addr.sin_zero), 0, 8);
	
	if(setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, (char*)&val, sizeof(val))<0)
	{
		perror("setsockopt");
		close(sockfd);
		return -1;
	}
	if(bind(sockfd, (struct sockaddr *)&my_addr, sizeof(struct sockaddr)) == -1)
	{
		perror("Server-bind() error lol!");
	}
	else printf("Server-bind() is Ok..\n");

	if(listen(sockfd, BACKLOG) == -1)
	{
		perror("listen() error lol!");
		exit(1);
	}
	else printf("listen () is OK...\n\n");

	sin_size = sizeof(struct sockaddr_in);

	while(1)
	{
		new_fd = accept(sockfd, (struct sockaddr *)&their_addr, &sin_size);
		printf("accept() is OK....\n\n");
		pid = fork();

		if(pid == -1)
		{
			perror("fork error\n");
			close(new_fd);
			exit(1);
		}
		else if(pid == 0)
		{	
			if (Send_Data(new_fd, INIT_MSG, sizeof(INIT_MSG)) == -1)
			{
				close(new_fd);
				close(sockfd);
				exit(1);
			}

			int request = Receive_Option(new_fd);
			if (request == -1)
			{
				close(new_fd);
				close(sockfd);
				exit(1);
			}

			if (request == LOG_IN)
			{
				do
            	{
					if (Receive_Data(new_fd, id, sizeof(id)) == -1 || Receive_Data(new_fd, pw, sizeof(pw)) == -1)
					{
						printf("Receive login information fail\n");
						break;
					}

					id[sizeof(id) - 1] = '\0';
					pw[sizeof(pw) - 1] = '\0';

					printf("=======================\nUser Information\nID : %s\n=======================\n", id);
					int auth_result = Check_Account(id, pw);
					if(auth_result == 1)
					{
						char client_ip[INET_ADDRSTRLEN];

						if (inet_ntop(AF_INET, &their_addr.sin_addr, client_ip, sizeof(client_ip)) == NULL)
						{
							perror("Get client IP");
							break;
						}

						int p2p_port = 0;
						if (Register_Client_Info(id, client_ip, &p2p_port) != 0)
						{
							printf("P2P port allocation failed: %s\n", id);

							snprintf(fail_msg, sizeof(fail_msg), "%s", FAIL_MSG);

							if (Send_Data(new_fd, fail_msg, sizeof(fail_msg)) == -1)
							{
								printf("Send allocation failure message error\n");
								break;
							}
							continue;
						}
						
						registered = 1;
						snprintf(succ_msg, sizeof(succ_msg), "Log-in success!! [%s] *^^*\n", id);

						if (Send_Data(new_fd, succ_msg, sizeof(succ_msg)) == -1)
						{
							printf("Send login success message error\n");
							break;
						}

						uint32_t network_port = htonl((uint32_t)p2p_port);
						if (Send_Data(new_fd, &network_port, sizeof(network_port)) == -1)
						{
							printf("Send P2P port failed\n");
							break;
						}
						printf("P2P port sent to client: %d\n", p2p_port);

						int option;
						while(1)
						{	
							if (Send_Data(new_fd, MENU_MSG, strlen(MENU_MSG)) == -1)
							{
								printf("Send menu fail\n");
								break;
							}
							option = Receive_Option(new_fd);

							if(option == -1)
							{
								printf("Receive option fail\n");
								break;
							}

							switch(option)
							{
								case SEND_FILE_LIST:
									int receive_option = Receive_Option(new_fd);
									if(receive_option == 1)
									{
										printf("Receive File List Request\n");
										char *list_data = NULL;
										uint32_t list_size = 0;
										int update_result = 1;

										printf("Receive File List Request\n");

										/* 1. 네트워크 데이터 수신 - 세마포어 잠금 없음 */
										if (Receive_List_Data(new_fd, &list_data, &list_size) != 0)
										{
											printf("Receive file list failed: %s\n", id);
										}
										else
										{
											/* 2. 수신 완료 후 세마포어 잠금 */
											if (Semaphore_P() == 0)
											{
												/* 3. 개인 목록 파일 갱신 */
												if (Update_Client_List_File(id, list_data, list_size) == 0)
												{
													/* 4. 공유 메모리 통합 목록 갱신 */
													if (Write_Full_Lists() == 0)
													{
														update_result = 0;
													}
												}

												/* 5. 모든 경로에서 잠금 해제 */
												if (Semaphore_V() != 0)
												{
													printf("Semaphore unlock failed\n");
													update_result = 1;
												}
											}

											free(list_data);
										}

										if (update_result == 0)
										{
											printf("File list updated successfully: %s\n", id);
										}
										else
										{
											printf("File list update failed: %s\n", id);
										}
										break;
									}
									else if (receive_option == 0)
									{
										printf("Client canceled file list transmission\n");
									}
									else
									{
										printf("Invalid receive option: %d\n", receive_option);
									}

									break;

								case DOWNLOAD_FILE:
									printf("Send Full File List Request\n");
									if (Write_Full_Lists() != 0)
										break;
									if (Send_List_File(new_fd, SERVER_FULL_LIST) != 0)
										printf("Send full file list failed\n");
									break;

								case LOG_OUT:
									printf("Client logout: %s\n", id);
    								break;
								default:
									printf("Invalid Option : %d\n", option);
									break;
							}
							if (option == LOG_OUT)
        						break;
						}
						break;
					}
					else if (auth_result == 0)
					{
						snprintf(fail_msg, sizeof(fail_msg), "%s", FAIL_MSG);

						if (Send_Data(new_fd, fail_msg, sizeof(fail_msg)) == -1)
						{
							printf("Send login fail message error\n");
							break;
						}

						printf("Login failed: %s\n", id);
						continue;
					}
					else
					{
						printf("Account database error\n");
						break;
					}
            	}while(1);
			}
			else if (request == CREATE_ACCOUNT)
			{
				printf("Create Account Request\n");

				if (Create_Account(new_fd) != 0)
				{
					printf("Account creation failed\n");
				}
			}
			else
			{
				printf("Invalid initial request: %d\n", request);
			}
			
			if (registered)
			{
				if (Remove_Client_Info(id) == 0)
				{
					;
				}
				else
				{
					printf("Failed to remove client session: %s\n", id);
				}

				registered = 0;
			}
			close(new_fd);
			close(sockfd);
			exit(0);
		}
		else
		{
			close(new_fd);
			while(waitpid(-1, NULL, WNOHANG) > 0);
		}
	}
	
	close(sockfd);
	return 0;
}



