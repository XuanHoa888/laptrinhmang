#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include <sys/socket.h>
#include <netinet/in.h>

#define PORT 8080
#define MAX_CLIENTS 100
#define BUFFER_SIZE 2048

typedef struct {
    int fd;
    char name[64];
    int is_authenticated;
} Client;

Client clients[MAX_CLIENTS];
pthread_mutex_t clients_mutex = PTHREAD_MUTEX_INITIALIZER;

// Hàm lấy thời gian thực định dạng YYYY/MM/DD hh:mm:ssAM/PM
void get_current_time(char *time_str, size_t max_len) {
    time_t raw_time;
    struct tm *time_info;
    time(&raw_time);
    time_info = localtime(&raw_time);
    strftime(time_str, max_len, "%Y/%m/%d %I:%M:%S%p", time_info);
}

// Hàm gửi tin nhắn tới tất cả client đã xác thực (trừ người gửi)
void broadcast(char *message, int sender_fd) {
    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].fd != 0 && clients[i].is_authenticated && clients[i].fd != sender_fd) {
            send(clients[i].fd, message, strlen(message), 0);
        }
    }
    pthread_mutex_unlock(&clients_mutex);
}

// Xử lý từng client trong một luồng riêng biệt
void *handle_client(void *arg) {
    int client_fd = *((int *)arg);
    free(arg);

    char buffer[BUFFER_SIZE];
    char client_name[64] = "";
    int read_size;

    // Vòng lặp yêu cầu xác thực đúng cú pháp "client_id: client_name"
    while (1) {
        char *req_msg = "nhap ten theo cu phap 'client_id: client_name':\n";
        send(client_fd, req_msg, strlen(req_msg), 0);

        read_size = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
        if (read_size <= 0) {
            close(client_fd);
            pthread_exit(NULL);
        }

        buffer[read_size] = '\0';
        buffer[strcspn(buffer, "\r\n")] = 0; // Xóa ký tự xuống dòng

        // Kiểm tra cú pháp bằng sscanf
        char prefix[32];
        if (sscanf(buffer, "%31[^:]: %63s", prefix, client_name) == 2 && strcmp(prefix, "client_id") == 0) {
            // Hợp lệ, cập nhật thông tin client
            pthread_mutex_lock(&clients_mutex);
            for (int i = 0; i < MAX_CLIENTS; i++) {
                if (clients[i].fd == client_fd) {
                    strcpy(clients[i].name, client_name);
                    clients[i].is_authenticated = 1;
                    break;
                }
            }
            pthread_mutex_unlock(&clients_mutex);

            char welcome[BUFFER_SIZE];
            snprintf(welcome, sizeof(welcome), "Xac thuc thanh cong! Chao mung [%s] den voi phong chat.\n", client_name);
            send(client_fd, welcome, strlen(welcome), 0);
            break; 
        } else {
            char *err_msg = "Sai cu phap!\n";
            send(client_fd, err_msg, strlen(err_msg), 0);
        }
    }

    // Vòng lặp nhận và chuyển tiếp dữ liệu chat
    while ((read_size = recv(client_fd, buffer, sizeof(buffer) - 1, 0)) > 0) {
        buffer[read_size] = '\0';
        buffer[strcspn(buffer, "\r\n")] = 0;

        if (strlen(buffer) == 0) continue;
        if (strcmp(buffer, "exit") == 0) break;

        // Tạo chuỗi log kèm thời gian thực
        char time_str[32];
        get_current_time(time_str, sizeof(time_str));

        char formatted_msg[BUFFER_SIZE];
        snprintf(formatted_msg, sizeof(formatted_msg), "%s %s: %s\n", time_str, client_name, buffer);
        
        printf("%s", formatted_msg); // Log tại server
        broadcast(formatted_msg, client_fd); // Gửi cho mọi người
    }

    // Xử lý khi client ngắt kết nối hoặc gõ exit
    close(client_fd);
    printf("Client [%s] da roi phong chat.\n", client_name);

    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].fd == client_fd) {
            clients[i].fd = 0;
            clients[i].is_authenticated = 0;
            memset(clients[i].name, 0, sizeof(clients[i].name));
            break;
        }
    }
    pthread_mutex_unlock(&clients_mutex);

    pthread_exit(NULL);
}

int main() {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int opt = 1;
    int addrlen = sizeof(address);

    memset(clients, 0, sizeof(clients));

    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("Socket that bai");
        exit(EXIT_FAILURE);
    }

    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt))) {
        perror("setsockopt that bai");
        exit(EXIT_FAILURE);
    }

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("Bind that bai");
        exit(EXIT_FAILURE);
    }

    if (listen(server_fd, 10) < 0) {
        perror("Listen that bai");
        exit(EXIT_FAILURE);
    }

    printf("Chat Server dang chay tren port %d...\n", PORT);

    while (1) {
        if ((new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t *)&addrlen)) < 0) {
            perror("Accept error");
            continue;
        }

        pthread_mutex_lock(&clients_mutex);
        int added = 0;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].fd == 0) {
                clients[i].fd = new_socket;
                clients[i].is_authenticated = 0;
                added = 1;
                break;
            }
        }
        pthread_mutex_unlock(&clients_mutex);

        if (!added) {
            char *reject = "Server day, vui long quay lai sau.\n";
            send(new_socket, reject, strlen(reject), 0);
            close(new_socket);
            continue;
        }

        pthread_t thread_id;
        int *new_sock_ptr = malloc(sizeof(int));
        *new_sock_ptr = new_socket;

        if (pthread_create(&thread_id, NULL, handle_client, (void *)new_sock_ptr) < 0) {
            perror("Khong the tao luong");
            free(new_sock_ptr);
            close(new_socket);
        }

        pthread_detach(thread_id);
    }

    close(server_fd);
    return 0;
}