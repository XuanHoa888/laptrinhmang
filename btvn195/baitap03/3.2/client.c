#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <arpa/inet.h>

#define PORT 8080
#define BUFFER_SIZE 1024

void* receive_messages(void* arg) {
    int sock_fd = *(int*)arg;
    char buffer[BUFFER_SIZE];
    int read_bytes;

    // Luồng này sẽ bị chặn ở recv để đợi tin nhắn
    while ((read_bytes = recv(sock_fd, buffer, sizeof(buffer) - 1, 0)) > 0) {
        buffer[read_bytes] = '\0';
        printf("\n[Đối phương]: %s", buffer);
        printf("[Bạn]: ");
        fflush(stdout);
    }

    // Khi đối phương tắt, Server gọi shutdown -> recv trả về 0 hoặc -1 lập tức phá nghẽn tại đây
    printf("\n\n[THÔNG BÁO] Đối phương đã ngắt kết nối. Đóng ứng dụng ngay lập tức.\n");
    close(sock_fd);
    exit(0); // Thoát toàn bộ chương trình ngay lập tức, phá nghẽn luồng gõ phím
}

int main() {
    int sock = 0;
    struct sockaddr_in serv_addr;
    char buffer[BUFFER_SIZE];

    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        printf("\n Lỗi tạo Socket \n");
        return -1;
    }

    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);

    if (inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr) <= 0) {
        printf("\n Địa chỉ không hợp lệ \n");
        return -1;
    }

    if (connect(sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
        printf("\n Kết nối thất bại \n");
        return -1;
    }

    printf("Đã kết nối. Chờ ghép cặp...\n");

    pthread_t recv_thread;
    pthread_create(&recv_thread, NULL, receive_messages, &sock);
    pthread_detach(recv_thread);

    // Luồng chính: Đọc từ bàn phím (Bị nghẽn tại fgets cho đến khi gõ)
    while (1) {
        printf("[Bạn]: ");
        fflush(stdout);
        if (fgets(buffer, sizeof(buffer), stdin) == NULL) {
            break;
        }
        
        if (send(sock, buffer, strlen(buffer), 0) <= 0) {
            break;
        }
    }

    close(sock);
    return 0;
}