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

#define LOG_IN              1
#define CREATE_ACCOUNT      2

#define SEND_FILE_LIST      1
#define RECEIVE_FULL_LIST   2
#define LOG_OUT             3

#define FAIL_MSG "Log in fail\n"

#define INIT_MSG "========================\nHello! I'm P2P File Sharing Server...\nPlease, LOG-IN!\n========================\n" \
                 "1. Log in\n" \
                 "2. Create Account\n" \
                 "Option : "

#define MENU_MSG "==============Select option=============\n" \
                 "1. Send File List\n" \
                 "2. Request File List\n" \
                 "3. Log out\n" \
                 "Select : "


#define USER1_ID "David"
#define USER1_PW "1234"
#define USER2_ID "Lucy"
#define USER2_PW "5678"


int Send_Data(int socket, const void *data, int len); 
int Send_List_File(int socket);

int Receive_Data(int socket, void *data, int len);
int Receive_List_File(int socket, const char *client_id);