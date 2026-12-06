#include "common.h"

int Send_Data(int socket, const void *data, int len)  //인자 자료형을 void로 선언해 범용적으로 활용한다.
{
    int total = 0;
    int byte = 0;
    const char *ptr = data;

    while(total < len)  //send함수가 반드시 len만큼 전송하지 않기에 while문 필요
    {
        byte = send(socket, ptr + total, len - total, 0); 

        if(byte <= 0)
            return -1;

        total += byte; 
    }
    return 0;
}

int Send_List_File(int socket, const char *filepath)
{
    FILE *fp = fopen(filepath, "rb");

    if(fp == NULL)
    {
        perror("Open file error");
        return 1;
    }

    fseek(fp, 0, SEEK_END);
    long filesize = ftell(fp);
    rewind(fp);

    if(filesize < 0 || filesize > UINT32_MAX)
    {
        fclose(fp);
        return 1;
    }

    uint32_t size = htonl((uint32_t)filesize);

    if(Send_Data(socket, &size, sizeof(size)) == -1)
    {
        fclose(fp);
        return 1;
    }

    char buf[256];
    size_t n;

    while((n = fread(buf, 1, sizeof(buf), fp)) > 0)
    {
        if(Send_Data(socket, buf, (int)n) == -1)
        {
            fclose(fp);
            return 1;
        }
    }

    if(ferror(fp))
    {
        fclose(fp);
        return 1;
    }

    fclose(fp);
    return 0;
}

int Receive_Data(int socket, void *data, int len)
{
    int total = 0;
    int byte = 0;
    char *ptr = data;

    while(total < len)
    {
        byte = recv(socket, ptr + total, len - total, 0);

        if(byte <= 0)
            return -1;

        total += byte;
    }
    return 0;
}

int Write_List_File(const char *filepath, const char *data, uint32_t size)
{
    FILE *fp = fopen(filepath, "wb");

    if (fp == NULL)
    {
        perror("Open list file");
        return 1;
    }

    if (fwrite(data, 1, size, fp) != size)
    {
        perror("Write list file");
        fclose(fp);
        return 1;
    }

    fclose(fp);
    return 0;
}


int Receive_List_File(int socket, const char *filepath)
{
    uint32_t network_size;
    uint32_t size;
    char *list = NULL;
    int result = 1;

    if (Receive_Data(socket, &network_size, sizeof(network_size)) == -1)
        return 1;

    size = ntohl(network_size);

    if (size > 1024 * 1024)
    {
        printf("File size exceeds limit\n");
        return 1;
    }

    list = malloc((size_t)size + 1);

    if (list == NULL)
        return 1;

    if (size > 0 && Receive_Data(socket, list, (int)size) == -1)
        goto cleanup;

    list[size] = '\0';

    if (Write_List_File(filepath, list, size) != 0)
        goto cleanup;

    result = 0;

cleanup:
    free(list);
    return result;
}
