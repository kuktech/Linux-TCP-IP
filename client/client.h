#include "../common.h"

#define P2P_FILENAME_SIZE 512
#define P2P_MAX_FILE_SIZE (100U * 1024U * 1024U)

int Send_Option(int socket, int option);
void Loading(const char *text, int sleep_count);

int Make_Share_Files(void);
int Renewal_List_File();

int Get_Password(char *pw, size_t size);

int P2P_Server(int port);

void Print_Full_List(const char *list_data);
int Select_P2P_File(const char *list_data, char *filename, char *ip, int *port);
int Connect_P2P(const char *ip, int port);

int P2P_Download_File(int socket, const char *filename);