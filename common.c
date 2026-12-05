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

int Send_List_File(int socket)
{
    FILE *fp = fopen("./file_list.txt", "rb");

    if(fp == NULL)
    {
        perror("Open file error");
        return 1;
    }

    fseek(fp, 0, SEEK_END);     //파일 포인터의 위치를 파일의 맨끝으로 이동.
    long filesize = ftell(fp);  //파일 포인터가 파일의 처음에서 떨어진 바이트를 반환.
    rewind(fp);                 //파일 포인터의 위치를 다시 맨처음으로 이동

    if(filesize < 0 || filesize > UINT32_MAX)   //uint32_t의 최댓값 이상일 시 용량 오류
    {
        fclose(fp);
        return 1;
    }

    uint32_t size = htonl((uint32_t)filesize);

    if(Send_Data(socket, &size, sizeof(size)) == -1)     //파일 사이즈를 먼저 전송
    {
        fclose(fp);
        return 1;
    }

    // 2. 파일 내용 전송
    char buf[256];
    size_t n;   // fread의 반환형은 size_t

    while((n = fread(buf, 1, sizeof(buf), fp)) > 0)
    {
        if(Send_Data(socket, buf, n) == -1)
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

int Receive_List_File(int socket, const char *client_id)
{
    uint32_t size;
    char *list;

    if (Receive_Data(socket, &size, sizeof(size)) == -1)
        return 1;

    size = ntohl(size);

    list = malloc((size_t)size + 1);

    if (list == NULL)
        return 1;

    if (Receive_Data(socket, list, (int)size) == -1)
    {
        free(list);
        return 1;
    }

    list[size] = '\0';

    return 0;
}