#include "../common.h"

int Send_Option(int socket, int option);
void Loading(const char *text, int sleep_count);

int Make_Share_Files(void);
int Renewal_List_File();

int Get_Password(char *pw, size_t size);

int P2P_Server(int port);

void Print_Full_List(void);
int Select_P2P_File(char *filename, char *ip, int *port);;
int Connect_P2P(const char *ip, int port);