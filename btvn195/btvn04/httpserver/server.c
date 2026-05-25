#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>

#define PORT 8080
#define BACKLOG 10
#define THREAD_POOL_SIZE 4
#define QUEUE_SIZE 20

// Hàng đợi vòng (Circular Queue)
int queue[QUEUE_SIZE];
int queue_size = 0;
int head = 0;
int tail = 0;

// Đồng bộ hóa dữ liệu dùng chung
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t cond = PTHREAD_COND_INITIALIZER; // Đã sửa lỗi khai báo ở đây

// Đẩy client socket vào hàng đợi
void enqueue(int client_fd) {
    pthread_mutex_lock(&mutex);
    if (queue_size < QUEUE_SIZE) {
        queue[tail] = client_fd;
        tail = (tail + 1) % QUEUE_SIZE;
        queue_size++;
        pthread_cond_signal(&cond); 
    } else {
        printf("[Hàng đợi đầy] Đã từ chối client: %d\n", client_fd);
        close(client_fd);
    }
    pthread_mutex_unlock(&mutex);
}

// Lấy client socket ra khỏi hàng đợi
int dequeue() {
    pthread_mutex_lock(&mutex);
    while (queue_size == 0) {
        pthread_cond_wait(&cond, &mutex); 
    }
    int client_fd = queue[head];
    head = (head + 1) % QUEUE_SIZE;
    queue_size--;
    pthread_mutex_unlock(&mutex);
    return client_fd;
}

// Xử lý logic HTTP Request (Theo slide 154)
void handle_client(int client) {
    char buf[256];
    int ret = recv(client, buf, sizeof(buf) - 1, 0);
    if (ret <= 0) {
        close(client);
        return;
    }
    buf[ret] = 0;
    puts(buf);

    char *msg = "HTTP/1.1 200 OK\r\n"
                "Content-Type: text/html; charset=UTF-8\r\n"
                "Connection: close\r\n\r\n"
                "<html><body><h1>Xin chao cac ban</h1></body></html>";
    
    send(client, msg, strlen(msg), 0);
    close(client);
}

// Hàm thực thi của Worker Thread
void* thread_worker(void* arg) {
    long thread_id = (long)arg;
    printf("Worker thread [%ld] sẵn sàng làm việc.\n", thread_id);
    
    while (1) {
        int client = dequeue();
        printf("Worker thread [%ld] đang xử lý client fd: %d\n", thread_id, client);
        handle_client(client);
    }
    return NULL;
}

int main() {
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener == -1) {
        perror("Lỗi tạo socket");
        exit(EXIT_FAILURE);
    }

    int opt = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    if (bind(listener, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("Lỗi gán cổng (Bind)");
        exit(EXIT_FAILURE);
    }

    if (listen(listener, BACKLOG) < 0) {
        perror("Lỗi lắng nghe (Listen)");
        exit(EXIT_FAILURE);
    }

    printf("HTTP Server Prethreading đang chạy trên port %d...\n", PORT);

    // Tạo Thread Pool
    pthread_t workers[THREAD_POOL_SIZE];
    for (long i = 0; i < THREAD_POOL_SIZE; i++) {
        if (pthread_create(&workers[i], NULL, thread_worker, (void*)i) != 0) {
            perror("Lỗi tạo luồng");
            exit(EXIT_FAILURE);
        }
    }

    // Vòng lặp chính chấp nhận kết nối
    while (1) {
        int client = accept(listener, NULL, NULL);
        if (client < 0) {
            perror("Lỗi kết nối (Accept)");
            continue;
        }
        enqueue(client);
    }

    close(listener);
    return 0;
}