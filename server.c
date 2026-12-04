
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>

#include <sys/socket.h>
#include <netinet/in.h>

#define SERVER_PORT 8080
#define BUFFER_SIZE 1024

/*
 * Gửi toàn bộ dữ liệu.
 * send() không đảm bảo gửi hết dữ liệu trong một lần gọi.
 */
static int send_all(int socket_fd, const char *data, size_t length) {
    size_t total_sent = 0;

    while (total_sent < length) {
        ssize_t sent = send(
            socket_fd,
            data + total_sent,
            length - total_sent,
            0
        );

        if (sent < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }

        if (sent == 0) {
            return -1;
        }

        total_sent += (size_t)sent;
    }

    return 0;
}

int main(void) {
    int server_fd;
    int client_fd;

    struct sockaddr_in server_addr;
    struct sockaddr_in client_addr;

    socklen_t client_len = sizeof(client_addr);

    char buffer[BUFFER_SIZE];
    char response[BUFFER_SIZE + 64];

    /* Tránh chương trình bị kết thúc khi client ngắt kết nối */
    signal(SIGPIPE, SIG_IGN);

    /* 1. Tạo socket */
    server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd < 0) {
        perror("socket");
        return 1;
    }

    /* Cho phép sử dụng lại địa chỉ và cổng */
    int opt = 1;

    if (setsockopt(
            server_fd,
            SOL_SOCKET,
            SO_REUSEADDR,
            &opt,
            sizeof(opt)
        ) < 0) {
        perror("setsockopt");
        close(server_fd);
        return 1;
    }

    /* 2. Thiết lập địa chỉ server */
    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(SERVER_PORT);

    /* 3. Bind socket với địa chỉ và cổng */
    if (bind(
            server_fd,
            (struct sockaddr *)&server_addr,
            sizeof(server_addr)
        ) < 0) {
        perror("bind");
        close(server_fd);
        return 1;
    }

    /* 4. Chuyển socket sang trạng thái lắng nghe */
    if (listen(server_fd, 5) < 0) {
        perror("listen");
        close(server_fd);
        return 1;
    }

    printf("====================================\n");
    printf("     MEETING SCHEDULER SERVER\n");
    printf("====================================\n");
    printf("Server dang lang nghe tai port %d...\n", SERVER_PORT);

    /* 5. Chấp nhận kết nối từ client */
    while (1) {
        client_fd = accept(
            server_fd,
            (struct sockaddr *)&client_addr,
            &client_len
        );

        if (client_fd < 0) {
            if (errno == EINTR) {
                continue;
            }

            perror("accept");
            continue;
        }

        printf("\nClient da ket noi!\n");

        /* 6. Giao tiếp với client */
        while (1) {
            ssize_t received = recv(
                client_fd,
                buffer,
                BUFFER_SIZE - 1,
                0
            );

            if (received < 0) {
            if (errno == EINTR) {
                continue;
            }

            perror("recv");
            break;
            }

            if (received == 0) {
            printf("Client da ngat ket noi.\n");
            break;
            }

            buffer[received] = '\0';

            printf("Client: %s", buffer);

            if (buffer[received - 1] != '\n') {
            printf("\n");
            }

            snprintf(
            response,
            sizeof(response),
            "Server da nhan: %s",
            buffer
            );

            if (send_all(
                client_fd,
                response,
                strlen(response)
            ) < 0) {
            perror("send");
            break;
            }
        }

        close(client_fd);
    }

    close(server_fd);
    return 0;
}
