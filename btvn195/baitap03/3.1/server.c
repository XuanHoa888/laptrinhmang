#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/stat.h>

#define PORT 8080
#define BUFFER_SIZE 1024
#define SHARE_DIR "./shared_files"

// Cấu trúc truyền tham số vào luồng cho từng client
typedef struct {
    int client_socket;
} client_t;

// Hàm xử lý logic với từng Client trên luồng riêng biệt
void *client_handler(void *arg) {
    int client_sock = ((client_t *)arg)->client_socket;
    free(arg); // Giải phóng cấu trúc tạm thời
    pthread_detach(pthread_self()); // Tự động giải phóng tài nguyên luồng khi kết thúc

    DIR *dir;
    struct dirent *ent;
    char buffer[BUFFER_SIZE];
    char file_list[8192] = "";
    char *file_names[100];
    int file_count = 0;

    // 1. Quét thư mục chia sẻ dữ liệu
    dir = opendir(SHARE_DIR);
    if (dir == NULL) {
        char *err_msg = "ERROR No files to download\r\n";
        send(client_sock, err_msg, strlen(err_msg), 0);
        close(client_sock);
        return NULL;
    }

    while ((ent = readdir(dir)) != NULL) {
        // Loại bỏ các thư mục hệ thống '.' và '..'
        if (strcmp(ent->d_name, ".") != 0 && strcmp(ent->d_name, "..") != 0) {
            file_names[file_count] = strdup(ent->d_name);
            file_count++;
        }
    }
    closedir(dir);

    // 2. Nếu thư mục trống, báo lỗi và ngắt kết nối luôn theo đề bài
    if (file_count == 0) {
        char *err_msg = "ERROR No files to download\r\n";
        send(client_sock, err_msg, strlen(err_msg), 0);
        close(client_sock);
        return NULL;
    }

    // 3. Đóng gói danh sách file gửi cho client: "OK N\r\n<file1>\r\n<file2>\r\n\r\n"
    sprintf(buffer, "OK %d\r\n", file_count);
    strcpy(file_list, buffer);

    for (int i = 0; i < file_count; i++) {
        strcat(file_list, file_names[i]);
        strcat(file_list, "\r\n");
        free(file_names[i]); 
    }
    strcat(file_list, "\r\n"); // Ký tự \r\n\r\n kết thúc danh sách

    send(client_sock, file_list, strlen(file_list), 0);

    // 4. Vòng lặp chờ nhận tên file yêu cầu tải từ client
    while (1) {
        memset(buffer, 0, BUFFER_SIZE);
        int bytes_received = recv(client_sock, buffer, BUFFER_SIZE - 1, 0);
        if (bytes_received <= 0) {
            break; // Client ngắt kết nối đột ngột
        }

        // Loại bỏ ký tự xuống dòng từ Client gửi lên (nếu có)
        buffer[strcspn(buffer, "\r\n")] = 0;

        // Định kích cỡ an toàn phòng chống cảnh báo -Wformat-truncation
        char file_path[BUFFER_SIZE + 64];
        snprintf(file_path, sizeof(file_path), "%s/%s", SHARE_DIR, buffer);

        // Kiểm tra file có thực sự tồn tại hay không
        struct stat st;
        if (stat(file_path, &st) == 0 && S_ISREG(st.st_mode)) {
            // File hợp lệ -> Gửi phản hồi: OK KichThuoc\r\n
            long file_size = st.st_size;
            char ok_msg[64];
            sprintf(ok_msg, "OK %ld\r\n", file_size);
            send(client_sock, ok_msg, strlen(ok_msg), 0);

            // Tiến hành đọc nội dung nhị phân và đẩy về phía Client
            FILE *f = fopen(file_path, "rb");
            if (f != NULL) {
                int bytes_read;
                while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, f)) > 0) {
                    send(client_sock, buffer, bytes_read, 0);
                }
                fclose(f);
            }
            break; // Hoàn tất quá trình gửi file, thoát để đóng kết nối
        } else {
            // Gửi thông báo lỗi và yêu cầu client thử lại (giữ kết nối liên tục)
            char *err_retry = "ERROR File not found. Please try again\r\n";
            send(client_sock, err_retry, strlen(err_retry), 0);
        }
    }

    close(client_sock);
    return NULL;
}

int main() {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int opt = 1;
    int addrlen = sizeof(address);

    // Đảm bảo thư mục dữ liệu tồn tại
    mkdir(SHARE_DIR, 0777);

    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("Socket failed");
        exit(EXIT_FAILURE);
    }

    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("Bind failed");
        exit(EXIT_FAILURE);
    }

    if (listen(server_fd, 10) < 0) {
        perror("Listen failed");
        exit(EXIT_FAILURE);
    }

    printf("Server đang chạy đa luồng tại port %d...\n", PORT);

    while (1) {
        if ((new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen)) < 0) {
            continue;
        }

        // Tạo vùng nhớ an toàn truyền socket vào Thread mới
        client_t *client = malloc(sizeof(client_t));
        client->client_socket = new_socket;

        pthread_t thread_id;
        if (pthread_create(&thread_id, NULL, client_handler, (void *)client) < 0) {
            perror("Không thể tạo luồng");
            free(client);
        }
    }

    close(server_fd);
    return 0;
}