#include "../common.h"
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>

#define SERV_IP "172.28.177.15"
#define BACKLOG 10

#define P2P_PORT_MIN 4460
#define P2P_PORT_MAX 4469
#define SERV_PORT    4465

#define SHARED_LIST_SIZE (12 * 1024 * 1024)
typedef struct
{
    size_t length;
    char buffer[SHARED_LIST_SIZE];
} Shared_List;

int Receive_Option(int socket);

int Private_Files_Init();

int Write_Full_Lists();

int Create_Account(int client_fd);
int Check_Account(const char *id, const char *pw);

int Register_Client_Info(const char *id, const char *ip, int *p2p_port);
int Remove_Client_Info(const char *id);

int Update_Client_Info(const char *id, const char *ip);

extern int shm_id;
extern int sem_id;
extern Shared_List *shared_list;

int Init_IPC(void);
void Cleanup_IPC(void);

int Semaphore_P(void);
int Semaphore_V(void);

int Update_Client_List_File(const char *id, const char *data, uint32_t size);