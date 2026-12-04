
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <pthread.h>

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "net.h"
#include "../common/protocol.h"
#include "../src/services.h"

static pthread_mutex_t client_mutex = PTHREAD_MUTEX_INITIALIZER;
static int active_clients = 0;

static void release_client_slot(void)
{
    pthread_mutex_lock(&client_mutex);
    active_clients--;
    pthread_mutex_unlock(&client_mutex);
}

static void *client_thread(void *arg)
{
    handle_client(arg);
    release_client_slot();
    return NULL;
}

int main(void)
{
    int server_fd;
    int opt = 1;

    struct sockaddr_in server_addr;

    /*
     * Khởi tạo Store và Services trước khi nhận request.
     * Với BACKEND=postgres, bước này kết nối PostgreSQL.
     */
    if (services_init() != ERR_SUCCESS) {
        fprintf(stderr, "[ERROR] Cannot initialize services\n");
        return EXIT_FAILURE;
    }

    /*
     * Đóng Store khi main kết thúc bình thường.
     */
    if (atexit(services_shutdown) != 0) {
        fprintf(stderr, "[ERROR] Cannot register services shutdown\n");
        services_shutdown();
        return EXIT_FAILURE;
    }

    printf("[INFO] Services initialized successfully\n");

    server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }

    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR,
                   &opt, sizeof(opt)) < 0) {
        perror("setsockopt");
        close(server_fd);
        return EXIT_FAILURE;
    }

    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(DEFAULT_PORT);

    if (bind(server_fd,
             (struct sockaddr *)&server_addr,
             sizeof(server_addr)) < 0) {
        perror("bind");
        close(server_fd);
        return EXIT_FAILURE;
    }

    if (listen(server_fd, MAX_CLIENTS) < 0) {
        perror("listen");
        close(server_fd);
        return EXIT_FAILURE;
    }

    printf("====================================\n");
    printf(" Meeting Scheduler TCP Server\n");
    printf(" Listening on port %d\n", DEFAULT_PORT);
    printf(" Maximum active clients: %d\n", MAX_CLIENTS);
    printf("====================================\n");

    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);

        int client_fd = accept(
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

        pthread_mutex_lock(&client_mutex);

        if (active_clients >= MAX_CLIENTS) {
            pthread_mutex_unlock(&client_mutex);

            printf("[REJECT] Maximum clients reached\n");
            close(client_fd);
            continue;
        }

        active_clients++;
        int current_clients = active_clients;

        pthread_mutex_unlock(&client_mutex);

        ClientInfo *client = malloc(sizeof(ClientInfo));

        if (client == NULL) {
            perror("malloc");
            close(client_fd);
            release_client_slot();
            continue;
        }

        client->client_fd = client_fd;
        client->client_port = ntohs(client_addr.sin_port);

        if (inet_ntop(AF_INET, &client_addr.sin_addr,
                      client->client_ip,
                      sizeof(client->client_ip)) == NULL) {
            strcpy(client->client_ip, "unknown");
        }

        pthread_t tid;

        int rc = pthread_create(
            &tid,
            NULL,
            client_thread,
            client
        );

        if (rc != 0) {
            fprintf(stderr, "pthread_create: %s\n", strerror(rc));

            close(client_fd);
            free(client);
            release_client_slot();
            continue;
        }

        pthread_detach(tid);

        printf("[ACTIVE] %d/%d clients\n",
               current_clients, MAX_CLIENTS);
    }

    close(server_fd);
    return EXIT_SUCCESS;
}
