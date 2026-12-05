#include "client.h"

int Send_Option(int socket, int option)
{
    uint32_t data = htonl((uint32_t)option);

    if(Send_Data(socket, &data, sizeof(data)) == -1)
    {
        return 1;
    }
    return 0;
}

void Loading(const char *text, int sleep_count)
{
    printf("%s", text);
    fflush(stdout);

    sleep(sleep_count);

    printf("\r\033[2K");
    fflush(stdout);
}

int Renewal_List_File()
{
	uint8_t i = 1;

    DIR *share = opendir("./share");
    if (share == 0) 
    {
        perror("Open share folder fail!\n");
        return 1;
    }
        
    FILE *fp = fopen("./file_list.txt", "w");
    if (fp == 0) {
        perror("Making list file error\n");
        return 1;
    }

    struct dirent *file_name;
    while((file_name = readdir(share)) != 0)
    {   
        if (!strcmp(file_name->d_name, ".") ||!strcmp(file_name->d_name, ".."))
        {
            continue;
        }
        else
        {
            fprintf(fp, "%d. %s\n", i, file_name->d_name);
            i++;
        }
    }
    fclose(fp);
    closedir(share);

    return 0;
}



int Get_Password(char *pw, size_t size)
{
    struct termios old_term, new_term;
    size_t i = 0;
    int ch;

    if (tcgetattr(STDIN_FILENO, &old_term) == -1)
        return 1;

    new_term = old_term;
    new_term.c_lflag &= ~(ECHO | ICANON);

    if (tcsetattr(STDIN_FILENO, TCSANOW, &new_term) == -1)
        return 1;

    while ((ch = getchar()) != '\n' && ch != EOF)
    {
        if (ch == 127 || ch == '\b')
        {
            if (i > 0)
            {
                i--;
                printf("\b \b");
                fflush(stdout);
            }
        }
        else if (i < size - 1 && ch >= 32 && ch <= 126)
        {
            pw[i++] = (char)ch;
            printf("*");
            fflush(stdout);
        }
    }

    pw[i] = '\0';

    tcsetattr(STDIN_FILENO, TCSANOW, &old_term);
    printf("\n");

    return 0;
}


