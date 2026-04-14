#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <pthread.h>

#define PORT 9002
#define BUFFER_SIZE 1024

int client_socket;

void *receive_handler(void *arg) {
    char buffer[BUFFER_SIZE];
    while (1) {
        int bytes_received = recv(client_socket, buffer, BUFFER_SIZE - 1, 0);
        if (bytes_received <= 0) break;
        buffer[bytes_received] = '\0';
        printf("%s\n", buffer);
    }
    return NULL;
}

int main() {
    struct sockaddr_in server_addr;
    pthread_t recv_thread;
    char buffer[BUFFER_SIZE];
    char filename[BUFFER_SIZE];

    client_socket = socket(AF_INET, SOCK_STREAM, 0);
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    connect(client_socket, (struct sockaddr*)&server_addr, sizeof(server_addr));
    printf("Connected to chat server.\n");

    pthread_create(&recv_thread, NULL, receive_handler, NULL);

    while (1) {
        fgets(buffer, BUFFER_SIZE, stdin);
        buffer[strcspn(buffer, "\n")] = '\0';

        if (strncmp(buffer, "PUT ", 4) == 0) {
            sscanf(buffer + 4, "%s", filename);
            send(client_socket, buffer, strlen(buffer), 0);
            FILE *fp = fopen(filename, "rb");
            if (!fp) {
                perror("File open failed");
                continue;
            }
            int n;
            while ((n = fread(buffer, 1, BUFFER_SIZE, fp)) > 0) {
                send(client_socket, buffer, n, 0);
            }
            fclose(fp);
            send(client_socket, "@@EOF@@", strlen("@@EOF@@"), 0);
            printf("File '%s' uploaded.\n", filename);
        } else if (strncmp(buffer, "GET ", 4) == 0) {
            sscanf(buffer + 4, "%s", filename);
            send(client_socket, buffer, strlen(buffer), 0);
            FILE *fp = fopen(filename, "wb");
            if (!fp) {
                perror("File write failed");
                continue;
            }
            while (1) {
                int bytes = recv(client_socket, buffer, BUFFER_SIZE, 0);
                if (bytes <= 0) break;
                if (bytes >= 7 && strncmp(buffer, "@@EOF@@", 7) == 0) break;
                char *eof = strstr(buffer, "@@EOF@@");
                if (eof) {
                    fwrite(buffer, 1, eof - buffer, fp);
                    break;
                }
                fwrite(buffer, 1, bytes, fp);
            }
            fclose(fp);
            printf("✅ File '%s' downloaded.\n", filename);

            fp = fopen(filename, "r");
            if (fp) {
                printf("\n📄 Content of %s:\n--------------------------\n", filename);
                char ch;
                while ((ch = fgetc(fp)) != EOF) putchar(ch);
                fclose(fp);
                printf("\n--------------------------\n");
            }
        } else {
            send(client_socket, buffer, strlen(buffer), 0);
        }
    }

    close(client_socket);
    return 0;
}
