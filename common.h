#include <stdio.h>          
#include <stdlib.h>         
#include <string.h>       
#include <unistd.h>         
#include <sys/types.h>     
#include <sys/socket.h>     
#include <netinet/in.h>    
#include <arpa/inet.h> 
#include <dirent.h>   
#include <stdint.h>
#include <sys/stat.h>
#include <errno.h>
#include <termios.h>
#include <sys/wait.h>
#include <sys/file.h>
#include <fcntl.h>
#include <signal.h>

#define LOG_IN              1
#define CREATE_ACCOUNT      2

#define SEND_FILE_LIST      1
#define DOWNLOAD_FILE       2
#define LOG_OUT             3

#define FAIL_MSG "Log in fail\n"

#define INIT_MSG "========================\nHello! I'm P2P File Sharing Server...\nPlease, LOG-IN!\n========================\n" \
                 "1. Log in\n" \
                 "2. Create Account\n" \
                 "Option : "

#define MENU_MSG "==============Select option=============\n" \
                 "1. Send File List\n" \
                 "2. Download file\n" \
                 "3. Log out\n" \
                 "Select : "

#define CLIENT_LIST      "./file_list.txt"
#define CLIENT_LIST_DIR  "./client_files"
#define SERVER_FULL_LIST "./private/full_list.txt"
#define CLIENT_FULL_LIST "./full_list.txt"


int Send_Data(int socket, const void *data, int len); 
int Send_List_File(int socket, const char *filepath);

int Receive_Data(int socket, void *data, int len);
int Write_List_File(const char *filepath, const char *data, uint32_t size);
int Receive_List_File(int socket, const char *filepath);

int Receive_List_Data(int socket, char **data, uint32_t *size);
