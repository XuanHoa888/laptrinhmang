#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>

#define PORT 8080
#define BUFFER_SIZE 1024

typedef struct {
    int client1_fd;
    int client2_fd;
} ChatPair;

void* forward_traffic(void* arg) {
    int* fds = (int*)arg;
    int src_fd = fds[0];
    int dest_fd = fds[1];
    char buffer[BUFFER_SIZE];
    int read_bytes;

    // Vòng lặp nhận dữ liệu
    while ((read_bytes = recv(src_fd, buffer, sizeof(buffer), 0)) > 0) {
        send(dest_fd, buffer, read_bytes, 0);
    }

    // NẾU 1 TRONG 2 CLIENT NGẮT KẾT NỐI:
    // Ép đóng cả 2 đầu đọc/ghi lập tức để giải phóng luồng kia đang bị nghẽn
    shutdown(src_fd, SHUT_RDWR);
    shutdown(dest_fd, SHUT_RDWR);
    close(src_fd);
    close(dest_fd);
    
    free(fds);
    return NULL;
}

void* handle_pair(void* arg) {
    ChatPair* pair = (ChatPair*)arg;
    pthread_t t1, t2;
    
    int* fds1 = malloc(2 * sizeof(int));
    int* fds2 = malloc(2 * sizeof(int));

    fds1[0] = pair->client1_fd; fds1[1] = pair->client2_fd;
    pthread_create(&t1, NULL, forward_traffic, (void*)fds1);

    fds2[0] = pair->client2_fd; fds2[1] = pair->client1_fd;
    pthread_create(&t2, NULL, forward_traffic, (void*)fds2);

    pthread_join(t1, NULL);
    pthread_join(t2, NULL);

    free(pair);
    printf("[SERVER] Một client ngắt kết nối -> Đã đóng toàn bộ cặp chat.\n");
    return NULL;
}

int main() {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int opt = 1;
    int addrlen = sizeof(address);
    int waiting_queue[2];
    int queue_count = 0;

    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("Socket failed");
        exit(EXIT_FAILURE);
    }

    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt))) {
        perror("setsockopt");
        exit(EXIT_FAILURE);
    }

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        perror("Bind failed");
        exit(EXIT_FAILURE);
    }

    if (listen(server_fd, 10) < 0) {
        perror("Listen failed");
        exit(EXIT_FAILURE);
    }

    printf("[SERVER] Đang chạy tại port %d...\n", PORT);

    while (1) {
        if ((new_socket = accept(server_fd, (struct sockaddr*)&address, (socklen_t*)&addrlen)) < 0) {
            perror("Accept failed");
            continue;
        }

        waiting_queue[queue_count++] = new_socket;
        printf("[SERVER] Client kết nối. Hàng đợi: %d/2\n", queue_count);

        if (queue_count == 2) {
            ChatPair* pair = malloc(sizeof(ChatPair));
            pair->client1_fd = waiting_queue[0];
            pair->client2_fd = waiting_queue[1];

            pthread_t pair_thread;
            pthread_create(&pair_thread, NULL, handle_pair, (void*)pair);
            pthread_detach(pair_thread);

            queue_count = 0; // Reset hàng đợi
        }
    }

    close(server_fd);
    return 0;
}