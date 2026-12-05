#include "../common.h"

int Receive_Option(int socket);

int Private_Files_Init();

int Write_List_File(const char *client_id, const char *data, uint32_t size);
int Write_Full_Lists();

int Create_Account(int client_fd);
int Check_Account(const char *id, const char *pw);
int Update_Client_Info(const char *id, const char *ip, unsigned int port);