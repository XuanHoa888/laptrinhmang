#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define PORT 8080
#define BUFFER_SIZE 1024

int main() {
    int sock = 0;
    struct sockaddr_in serv_addr;
    char buffer[BUFFER_SIZE] = {0};

    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        printf("\n Lỗi tạo Socket \n");
        return -1;
    }

    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);

    if (inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr) <= 0) {
        printf("\nĐịa chỉ không hợp lệ \n");
        return -1;
    }

    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        printf("\nKết nối thất bại \n");
        return -1;
    }

    // 1. Nhận phản hồi danh sách file đầu tiên từ Server
    int n = recv(sock, buffer, BUFFER_SIZE - 1, 0);
    if (n <= 0) {
        printf("Không nhận được phản hồi từ Server.\n");
        close(sock);
        return -1;
    }
    buffer[n] = '\0';
    printf("--- Phản hồi từ Server ---\n%s", buffer);

    // Nếu Server báo trống thư mục (ERROR), Client kết thúc luôn
    if (strncmp(buffer, "ERROR", 5) == 0) {
        close(sock);
        return 0;
    }

    // 2. Vòng lặp gửi tên file muốn tải lên Server
    while (1) {
        char file_name[256];
        printf("Nhập tên file muốn tải: ");
        fgets(file_name, sizeof(file_name), stdin);
        
        // Gửi chuỗi tên file (gồm cả dấu xuống dòng) sang Server
        send(sock, file_name, strlen(file_name), 0);

        // Nhận kết quả kiểm tra file từ Server
        memset(buffer, 0, BUFFER_SIZE);
        n = recv(sock, buffer, BUFFER_SIZE - 1, 0);
        if (n <= 0) break;
        buffer[n] = '\0';

        if (strncmp(buffer, "OK", 2) == 0) {
            printf("Server xác nhận: %s", buffer);
            
            // Lấy kích thước file
            long file_size;
            sscanf(buffer, "OK %ld", &file_size);
            
            // Chuẩn hóa tên file cục bộ để lưu trữ hạ tầng máy khách
            file_name[strcspn(file_name, "\r\n")] = 0;
            char out_name[320];
            snprintf(out_name, sizeof(out_name), "downloaded_%s", file_name);
            
            // Nhận luồng nhị phân nội dung file
            FILE *f = fopen(out_name, "wb");
            long total_received = 0;
            
            while (total_received < file_size) {
                n = recv(sock, buffer, BUFFER_SIZE, 0);
                if (n <= 0) break;
                fwrite(buffer, 1, n, f);
                total_received += n;
            }
            fclose(f);
            printf("Tải file thành công! Đã lưu tại: %s\n", out_name);
            break; // Tải xong, thoát chương trình kết thúc phiên kết nối
        } else {
            // Xuất thông báo lỗi chi tiết bắt nhập lại
            printf("%s", buffer);
        }
    }

    close(sock);
    return 0;
}