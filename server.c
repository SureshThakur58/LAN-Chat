#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <pthread.h>

#define PORT 9002
#define MAX_CLIENTS 10
#define BUFFER_SIZE 1024

int clients[MAX_CLIENTS];
int client_count = 0;
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void broadcast_message(char *message, int sender_socket) {
    pthread_mutex_lock(&lock);
    for (int i = 0; i < client_count; i++) {
        if (clients[i] != sender_socket) {
            send(clients[i], message, strlen(message), 0);
        }
    }
    pthread_mutex_unlock(&lock);
}

void *handle_client(void *arg) {
    int client_socket = *(int *)arg;
    free(arg);
    char buffer[BUFFER_SIZE];
    char command[BUFFER_SIZE], filename[BUFFER_SIZE];

    while (1) {
        int bytes_received = recv(client_socket, buffer, sizeof(buffer), 0);
        if (bytes_received <= 0) {
            break;
        }
        buffer[bytes_received] = '\0';

        if (strncmp(buffer, "PUT ", 4) == 0) {
            sscanf(buffer + 4, "%s", filename);
            FILE *fp = fopen(filename, "wb");
            if (!fp) {
                perror("File open error");
                continue;
            }
            while (1) {
                bytes_received = recv(client_socket, buffer, BUFFER_SIZE, 0);
                buffer[bytes_received] = '\0';
                if (strcmp(buffer, "@@EOF@@") == 0) break;
                fwrite(buffer, 1, bytes_received, fp);
            }
            fclose(fp);
        } else if (strncmp(buffer, "GET ", 4) == 0) {
            sscanf(buffer + 4, "%s", filename);
            FILE *fp = fopen(filename, "rb");
            if (!fp) {
                perror("File read error");
                continue;
            }
            while ((bytes_received = fread(buffer, 1, BUFFER_SIZE, fp)) > 0) {
                send(client_socket, buffer, bytes_received, 0);
            }
            fclose(fp);
            send(client_socket, "@@EOF@@", strlen("@@EOF@@"), 0);
        } else {
            broadcast_message(buffer, client_socket);
        }
    }

    close(client_socket);
    pthread_mutex_lock(&lock);
    for (int i = 0; i < client_count; i++) {
        if (clients[i] == client_socket) {
            for (int j = i; j < client_count - 1; j++) {
                clients[j] = clients[j + 1];
            }
            client_count--;
            break;
        }
    }
    pthread_mutex_unlock(&lock);
    return NULL;
}

int main() {
    int server_socket = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in server_addr, client_addr;
    socklen_t addr_size = sizeof(struct sockaddr_in);
    pthread_t tid;

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = INADDR_ANY;

    bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr));
    listen(server_socket, 10);

    printf("Server running on port %d\n", PORT);

    while (1) {
        int client_socket = accept(server_socket, (struct sockaddr*)&client_addr, &addr_size);
        pthread_mutex_lock(&lock);
        if (client_count < MAX_CLIENTS) {
            int *new_sock = malloc(sizeof(int));
            *new_sock = client_socket;
            clients[client_count++] = client_socket;
            pthread_create(&tid, NULL, handle_client, new_sock);
        } else {
            close(client_socket);
        }
        pthread_mutex_unlock(&lock);
    }

    return 0;
}
