#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define PORT 8080
#define BUFFER_SIZE 2048

void *receive_handler(void *arg) {
    int sock_fd = *((int *)arg);
    char buffer[BUFFER_SIZE];
    int read_size;

    while ((read_size = recv(sock_fd, buffer, sizeof(buffer) - 1, 0)) > 0) {
        buffer[read_size] = '\0';
        printf("%s", buffer);
    }
    
    if (read_size == 0) printf("\nServer da dong ket noi.\n");
    exit(0);
}

int main() {
    int sock_fd;
    struct sockaddr_in serv_addr;
    char buffer[BUFFER_SIZE];

    if ((sock_fd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        printf("\nLoi tao socket\n");
        return -1;
    }

    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);

    if (inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr) <= 0) {
        printf("\nDia chi IP loi\n");
        return -1;
    }

    if (connect(sock_fd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        printf("\nKet noi Server that bai\n");
        return -1;
    }

    pthread_t recv_thread;
    pthread_create(&recv_thread, NULL, receive_handler, (void *)&sock_fd);
    pthread_detach(recv_thread);

    while (fgets(buffer, sizeof(buffer), stdin) != NULL) {
        buffer[strcspn(buffer, "\r\n")] = 0;
        if (send(sock_fd, buffer, strlen(buffer), 0) < 0) break;
        if (strcmp(buffer, "exit") == 0) break;
    }

    close(sock_fd);
    return 0;
}