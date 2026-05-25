#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define PORT 8080
#define MAX_CLIENTS 10
#define BUFFER_SIZE 1024

// Định nghĩa trạng thái của từng client
typedef enum {
    STATE_WAIT_AUTH,
    STATE_AUTHENTICATED
} ClientState;

typedef struct {
    int fd;
    ClientState state;
} ClientInfo;

// Hàm kiểm tra thông tin đăng nhập từ file dữ liệu
int check_auth(const char *username, const char *password) {
    FILE *f = fopen("databases.txt", "r");
    if (!f) {
        perror("Không thể mở file databases.txt");
        return 0;
    }
    char u[50], p[50];
    while (fscanf(f, "%49s %49s", u, p) == 2) {
        if (strcmp(username, u) == 0 && strcmp(password, p) == 0) {
            fclose(f);
            return 1; // Đúng tài khoản
        }
    }
    fclose(f);
    return 0; // Sai tài khoản
}

// Hàm thực thi lệnh hệ thống và trả kết quả về cho client
void execute_command(int client_fd, const char *cmd) {
    char sys_cmd[BUFFER_SIZE + 32];
    // Định hướng kết quả ra out.txt theo yêu cầu đề bài
    snprintf(sys_cmd, sizeof(sys_cmd), "%s > out.txt 2>&1", cmd);
    
    // Chạy lệnh bằng hàm system()
    int ret = system(sys_cmd);
    if (ret == -1) {
        char *err = "Lỗi thực thi lệnh.\n";
        send(client_fd, err, strlen(err), 0);
        return;
    }

    // Đọc file out.txt và gửi lại cho client
    FILE *f = fopen("out.txt", "r");
    if (f) {
        char file_buf[BUFFER_SIZE];
        while (fgets(file_buf, sizeof(file_buf), f) != NULL) {
            send(client_fd, file_buf, strlen(file_buf), 0);
        }
        fclose(f);
    } else {
        char *err = "Không thể mở file kết quả.\n";
        send(client_fd, err, strlen(err), 0);
    }
}

int main() {
    int server_fd, new_socket, max_fd;
    struct sockaddr_in address;
    int addrlen = sizeof(address);
    char buffer[BUFFER_SIZE];

    // Mảng quản lý danh sách client
    ClientInfo clients[MAX_CLIENTS];
    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].fd = -1;
        clients[i].state = STATE_WAIT_AUTH;
    }

    // Tạo socket
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("Tạo socket thất bại");
        exit(EXIT_FAILURE);
    }

    // Set socket option để tái sử dụng cổng tránh lỗi Address already in use
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    // Bind socket vào port
    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("Bind thất bại");
        exit(EXIT_FAILURE);
    }

    // Lắng nghe kết nối
    if (listen(server_fd, 3) < 0) {
        perror("Listen thất bại");
        exit(EXIT_FAILURE);
    }

    printf("Telnet Server đang chạy trên port %d...\n", PORT);

    fd_set readfds;

    while (1) {
        // Xóa và thiết lập tập fd_set
        FD_ZERO(&readfds);
        FD_SET(server_fd, &readfds);
        max_fd = server_fd;

        for (int i = 0; i < MAX_CLIENTS; i++) {
            int sd = clients[i].fd;
            if (sd > 0) {
                FD_SET(sd, &readfds);
            }
            if (sd > max_fd) {
                max_fd = sd;
            }
        }

        // Chờ sự kiện bằng select()
        int activity = select(max_fd + 1, &readfds, NULL, NULL, NULL);
        if (activity < 0) {
            perror("Lỗi select");
        }

        // 1. Xử lý kết nối mới từ Client
        if (FD_ISSET(server_fd, &readfds)) {
            if ((new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen)) < 0) {
                perror("Lỗi accept");
                exit(EXIT_FAILURE);
            }

            printf("Kết nối mới: FD=%d, IP=%s, Port=%d\n", new_socket, inet_ntoa(address.sin_addr), ntohs(address.sin_port));

            // Gửi yêu cầu đăng nhập ngay khi kết nối thành công
            char *welcome = "Chào mừng bạn đến với Telnet Server. Vui lòng nhập user và pass (Ví dụ: admin admin):\n";
            send(new_socket, welcome, strlen(welcome), 0);

            // Thêm vào mảng quản lý
            for (int i = 0; i < MAX_CLIENTS; i++) {
                if (clients[i].fd == -1) {
                    clients[i].fd = new_socket;
                    clients[i].state = STATE_WAIT_AUTH;
                    break;
                }
            }
        }

        // 2. Xử lý I/O từ các client cũ đã kết nối
        for (int i = 0; i < MAX_CLIENTS; i++) {
            int sd = clients[i].fd;

            if (sd > 0 && FD_ISSET(sd, &readfds)) {
                memset(buffer, 0, BUFFER_SIZE);
                int valread = recv(sd, buffer, BUFFER_SIZE - 1, 0);

                if (valread <= 0) {
                    // Client ngắt kết nối
                    printf("Client FD=%d đã ngắt kết nối.\n", sd);
                    close(sd);
                    clients[i].fd = -1;
                } else {
                    // Loại bỏ ký tự xuống dòng (\n, \r) do telnet gửi kèm ở cuối chuỗi
                    while(valread > 0 && (buffer[valread-1] == '\n' || buffer[valread-1] == '\r')) {
                        buffer[valread-1] = '\0';
                        valread--;
                    }

                    if (strlen(buffer) == 0) continue;

                    // Xử lý theo trạng thái của client
                    if (clients[i].state == STATE_WAIT_AUTH) {
                        char username[50] = {0};
                        char password[50] = {0};

                        // Tách chuỗi dạng "user pass" từ buffer
                        if (sscanf(buffer, "%49s %49s", username, password) == 2) {
                            if (check_auth(username, password)) {
                                clients[i].state = STATE_AUTHENTICATED;
                                char *msg = "Đăng nhập thành công! Hãy nhập lệnh hệ thống:\n";
                                send(sd, msg, strlen(msg), 0);
                            } else {
                                char *msg = "Lỗi đăng nhập! Vui lòng nhập lại user và pass:\n";
                                send(sd, msg, strlen(msg), 0);
                            }
                        } else {
                            char *msg = "Sai định dạng. Vui lòng nhập lại dạng: [username] [password]\n";
                            send(sd, msg, strlen(msg), 0);
                        }
                    } 
                    else if (clients[i].state == STATE_AUTHENTICATED) {
                        // Nếu đã xác thực, xem chuỗi nhận được là một lệnh hệ thống
                        if (strcmp(buffer, "exit") == 0) {
                            char *msg = "Tạm biệt!\n";
                            send(sd, msg, strlen(msg), 0);
                            close(sd);
                            clients[i].fd = -1;
                        } else {
                            execute_command(sd, buffer);
                        }
                    }
                }
            }
        }
    }
    return 0;
}