#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <pthread.h>

#define PORT 8080
#define BUFFER_SIZE 1024

int get_formatted_time(const char *format, char *output, size_t max_len) {
    time_t raw_time = time(NULL);
    struct tm *time_info = localtime(&raw_time);

    if (strcmp(format, "dd/mm/yyyy") == 0) {
        strftime(output, max_len, "%d/%m/%Y\n", time_info);
    } else if (strcmp(format, "dd/mm/yy") == 0) {
        strftime(output, max_len, "%d/%m/%y\n", time_info);
    } else if (strcmp(format, "mm/dd/yyyy") == 0) {
        strftime(output, max_len, "%m/%d/%Y\n", time_info);
    } else if (strcmp(format, "mm/dd/yy") == 0) {
        strftime(output, max_len, "%m/%d/%y\n", time_info);
    } else {
        return 0; 
    }
    return 1;
}

void *client_handler(void *client_void_ptr) {
    int client_fd = *((int *)client_void_ptr);
    free(client_void_ptr); 

    pthread_detach(pthread_self());

    char buffer[BUFFER_SIZE];
    char response[BUFFER_SIZE];
    char cmd[32], format[32];

    char *welcome = "Lenh hop le: GET_TIME [format]\nVi du: GET_TIME dd/mm/yyyy\n";
    send(client_fd, welcome, strlen(welcome), 0);

    while (1) {
        memset(buffer, 0, BUFFER_SIZE);
        int valread = recv(client_fd, buffer, BUFFER_SIZE - 1, 0);

        if (valread <= 0) {
            break; 
        }

        while (valread > 0 && (buffer[valread - 1] == '\n' || buffer[valread - 1] == '\r')) {
            buffer[valread - 1] = '\0';
            valread--;
        }

        if (strlen(buffer) == 0) continue;

        memset(cmd, 0, sizeof(cmd));
        memset(format, 0, sizeof(format));
        
        int parsed = sscanf(buffer, "%31s %31s", cmd, format);

        if (parsed == 2 && strcmp(cmd, "GET_TIME") == 0) {
            if (get_formatted_time(format, response, sizeof(response))) {
                send(client_fd, response, strlen(response), 0);
            } else {
                char *err_format = "Loi: Dinh dang format khong duoc ho tro.\n";
                send(client_fd, err_format, strlen(err_format), 0);
            }
        } else {
            char *err_cmd = "Loi: Sai cu phap lenh. Phai la 'GET_TIME [format]'.\n";
            send(client_fd, err_cmd, strlen(err_cmd), 0);
        }
    }

    close(client_fd);
    return NULL;
}

int main() {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int addrlen = sizeof(address);

    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        exit(EXIT_FAILURE);
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        exit(EXIT_FAILURE);
    }

    if (listen(server_fd, 10) < 0) {
        exit(EXIT_FAILURE);
    }

    printf("Time Server Da Luong dang chay tren port %d...\n", PORT);

    while (1) {
        new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen);
        if (new_socket < 0) {
            continue;
        }

        int *client_sock_ptr = malloc(sizeof(int));
        *client_sock_ptr = new_socket;

        pthread_t thread_id;
        if (pthread_create(&thread_id, NULL, client_handler, (void *)client_sock_ptr) < 0) {
            free(client_sock_ptr);
            close(new_socket);
        }
    }

    close(server_fd);
    return 0;
}