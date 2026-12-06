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
						int register_result = 1;
						int lock_acquired = 0;

						if (Semaphore_P() != 0)
						{
							printf("Semaphore lock failed during login\n");
							break;
						}

						lock_acquired = 1;

						/* 1. clients.db에 접속 정보 등록 */
						if (Register_Client_Info(id, client_ip, &p2p_port) == 0)
						{
							/* 2. 통합 목록 갱신 */
							if (Write_Full_Lists() == 0)
							{
								register_result = 0;
								registered = 1;
							}
							else
							{
								printf("Full list update failed after registration\n");

								/* 통합 목록 갱신 실패 시 DB 등록 롤백 */
								if (Remove_Client_Info(id) == 0)
								{
									Write_Full_Lists();
								}
								else
								{
									/* 롤백 실패 시 공통 정리부에서 재시도 */
									registered = 1;
								}
							}
						}

						/* 3. 공유 자원 접근 종료 */
						if (lock_acquired && Semaphore_V() != 0)
						{
							printf("Semaphore unlock failed during login\n");
							close(new_fd);
							close(sockfd);
							exit(1);
						}

						if (register_result != 0)
						{
							printf("P2P port allocation or list update failed: %s\n", id);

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
							{
								int receive_option = Receive_Option(new_fd);

								if (receive_option == 1)
								{
									char filepath[128];
									char temp_path[] = "./client_files/.upload.XXXXXX";

									int temp_fd;
									int update_result = 1;
									int lock_result = 0;

									/* 사용자 파일 경로 생성 */
									if (id[0] == '\0' ||
										strchr(id, '/') != NULL ||
										strchr(id, '\\') != NULL ||
										strcmp(id, ".") == 0 ||
										strcmp(id, "..") == 0)
									{
										printf("Invalid client ID\n");
										break;
									}

									int path_len = snprintf(filepath, sizeof(filepath),
															"./client_files/%s.txt", id);

									if (path_len < 0 || (size_t)path_len >= sizeof(filepath))
									{
										printf("File path is too long\n");
										break;
									}

									/* 1. 고유한 임시 파일 생성 */
									temp_fd = mkstemp(temp_path);

									if (temp_fd == -1)
									{
										perror("Create temporary file");
										break;
									}

									close(temp_fd);

									/* 2. Receive_List_File로 파일 수신 및 임시 저장 */
									if (Receive_List_File(new_fd, temp_path) != 0)
									{
										printf("Receive file list failed: %s\n", id);
										unlink(temp_path);
										break;
									}

									/* 3. 공유 자원 접근 시작 */
									if (Semaphore_P() != 0)
									{
										unlink(temp_path);
										break;
									}

									lock_result = 1;

									/* 4. 개인 파일 목록 교체 */
									if (rename(temp_path, filepath) == 0)
									{
										/* 5. 통합 목록을 공유 메모리에 갱신 */
										if (Write_Full_Lists() == 0)
											update_result = 0;
									}
									else
									{
										perror("Replace client file list");
										unlink(temp_path);
									}

									/* 6. 공유 자원 접근 종료 */
									if (lock_result && Semaphore_V() != 0)
									{
										printf("Semaphore unlock failed\n");
										update_result = 1;
									}

									if (update_result == 0)
										printf("File list updated successfully: %s\n", id);
									else
										printf("File list update failed: %s\n", id);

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
							}
							case DOWNLOAD_FILE:
							{
								char *list_copy = NULL;
								size_t list_size = 0;
								uint32_t network_size;
								int send_result = 1;

								printf("Send Full File List Request\n");

								/* 1. 공유 메모리 접근 시작 */
								if (Semaphore_P() != 0)
									break;

								/* 2. 통합 목록 갱신 */
								if (Write_Full_Lists() == 0)
								{
									list_size = shared_list->length;

									list_copy = malloc(list_size > 0 ? list_size : 1);

									if (list_copy != NULL)
									{
										memcpy(list_copy, shared_list->buffer, list_size);
										send_result = 0;
									}
								}

								/* 3. 공유 메모리 접근 종료 */
								if (Semaphore_V() != 0)
								{
									printf("Semaphore unlock failed\n");
									free(list_copy);
									break;
								}

								if (send_result != 0)
								{
									printf("Full list copy failed\n");
									free(list_copy);
									break;
								}

								/* 4. 세마포어 해제 후 네트워크 전송 */
								network_size = htonl((uint32_t)list_size);

								if (Send_Data(new_fd, &network_size, sizeof(network_size)) == 0 &&
									Send_Data(new_fd, list_copy, (int)list_size) == 0)
								{
									printf("Full file list sent successfully\n");
								}
								else
								{
									printf("Send full file list failed\n");
								}

								free(list_copy);
								break;
							}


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
    		int remove_result = 1;

			if (Semaphore_P() == 0)
			{
				/* 1. clients.db에서 접속 정보 제거 */
				if (Remove_Client_Info(id) == 0)
				{
					/* 2. 통합 목록 갱신 */
					if (Write_Full_Lists() == 0)
					{
						remove_result = 0;
					}
					else
					{
						printf("Full list update failed after logout: %s\n", id);
					}

					/* DB에서는 제거됐으므로 재삭제하지 않음 */
					registered = 0;
				}
				else
				{
					printf("Failed to remove client session: %s\n", id);
				}

				/* 3. 공유 자원 접근 종료 */
				if (Semaphore_V() != 0)
				{
					printf("Semaphore unlock failed during logout\n");
					close(new_fd);
					close(sockfd);
					exit(1);
				}
				}
				else
				{
					printf("Semaphore lock failed during logout: %s\n", id);
				}

				if (remove_result != 0)
					printf("Client cleanup was not completed successfully: %s\n", id);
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



