
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

#include <sys/socket.h>
#include <arpa/inet.h>

#define SERVER_PORT 8080
#define SERVER_IP "127.0.0.1"
#define BUFFER_SIZE 1024

int main(void) {
    int sock_fd;
    struct sockaddr_in server_addr;
    char message[BUFFER_SIZE];
    char response[BUFFER_SIZE];

    // 1. Tao socket
    sock_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (sock_fd < 0) {
        perror("socket");
        return 1;
    }

    // 2. Cau hinh dia chi server
    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);

    if (inet_pton(AF_INET, SERVER_IP, &server_addr.sin_addr) <= 0) {
        perror("inet_pton");
        close(sock_fd);
        return 1;
    }

    // 3. Ket noi den server
    if (connect(
            sock_fd,
            (struct sockaddr *)&server_addr,
            sizeof(server_addr)
        ) < 0) {
        perror("connect");
        close(sock_fd);
        return 1;
    }

    printf("Da ket noi den Meeting Scheduler Server!\n");
    printf("Nhap 'exit' de ngat ket noi.\n");

    // 4. Gui va nhan du lieu
    while (1) {
        printf("\nClient: ");
        fflush(stdout);

        if (fgets(message, sizeof(message), stdin) == NULL) {
            break;
        }

        message[strcspn(message, "\n")] = '\0';

        if (strcmp(message, "exit") == 0) {
            break;
        }

        char send_buffer[BUFFER_SIZE];

        snprintf(send_buffer, sizeof(send_buffer), "%s\n", message);

        size_t length = strlen(send_buffer);
        size_t total_sent = 0;

        while (total_sent < length) {
            ssize_t sent = send(
                sock_fd,
                send_buffer + total_sent,
                length - total_sent,
                0
            );

            if (sent < 0) {
                if (errno == EINTR) continue;
                perror("send");
                goto cleanup;
            }

            if (sent == 0) goto cleanup;

            total_sent += (size_t)sent;
        }

        // CP4 tam thoi nhan mot lan phan hoi
        ssize_t received = recv(
            sock_fd,
            response,
            sizeof(response) - 1,
            0
        );

        if (received <= 0) {
            if (received < 0) perror("recv");
            break;
        }

        response[received] = '\0';
        printf("Server: %s\n", response);
    }

cleanup:
    close(sock_fd);
    printf("Da ngat ket noi.\n");

    return 0;
}
