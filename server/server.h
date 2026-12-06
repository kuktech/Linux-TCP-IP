#include "../common.h"

#define SERV_IP "172.28.177.15"
#define BACKLOG 10

#define P2P_PORT_MIN 4460
#define P2P_PORT_MAX 4469
#define SERV_PORT    4465

int Receive_Option(int socket);

int Private_Files_Init();

int Write_Full_Lists();

int Create_Account(int client_fd);
int Check_Account(const char *id, const char *pw);

int Register_Client_Info(const char *id, const char *ip, int *p2p_port);
int Remove_Client_Info(const char *id);

int Update_Client_Info(const char *id, const char *ip);