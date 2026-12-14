
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <pthread.h>
#include <sys/stat.h>

#include "net.h"
#include "dispatcher.h"

#include "../common/protocol.h"
#include "../common/framing.h"
#include "../common/protocol_json.h"

static pthread_mutex_t traffic_log_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Append one protocol message to logs/traffic-YYYY-MM-DD.log. */
static void log_traffic(const char *direction, const ClientInfo *client,
                        const char *message, size_t message_len)
{
    time_t now = time(NULL);
    struct tm tm_now;
    char date[16], timestamp[32], path[128];

    if (localtime_r(&now, &tm_now) == NULL) return;
    strftime(date, sizeof(date), "%Y-%m-%d", &tm_now);
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &tm_now);
    (void)mkdir("logs", 0755);
    snprintf(path, sizeof(path), "logs/traffic-%s.log", date);

    /* Keep protocol fields while masking credentials in REGISTER/LOGIN. */
    char *safe_message = NULL;
    if (strcmp(direction, "CLIENT->SERVER") == 0) {
        cJSON *json = cJSON_ParseWithLength(message, message_len);
        cJSON *data = json ? cJSON_GetObjectItemCaseSensitive(json, "data") : NULL;
        cJSON *password = data ? cJSON_GetObjectItemCaseSensitive(data, "password") : NULL;
        if (cJSON_IsString(password)) {
            cJSON_SetValuestring(password, "[REDACTED]");
            safe_message = cJSON_PrintUnformatted(json);
        }
        if (json) cJSON_Delete(json);
    }
    const char *logged_message = safe_message ? safe_message : message;
    size_t logged_len = safe_message ? strlen(safe_message) : message_len;

    pthread_mutex_lock(&traffic_log_mutex);
    FILE *file = fopen(path, "a");
    if (file != NULL) {
        fprintf(file, "[%s] %s %s:%u %.*s\n", timestamp, direction,
                client->client_ip, client->client_port,
                (int)logged_len, logged_message);
        fclose(file);
    }
    pthread_mutex_unlock(&traffic_log_mutex);
    free(safe_message);
}

void *handle_client(void *arg)
{
    ClientInfo *client = (ClientInfo *)arg;

    if (client == NULL) {
        return NULL;
    }

    session_init(&client->session);

    int client_fd = client->client_fd;

    printf("[CONNECT] %s:%u (fd=%d)\n",
           client->client_ip,
           client->client_port,
           client_fd);

    FramingReader reader;

    if (framing_reader_init(&reader, client_fd, MAX_REQ_LINE) < 0) {
        fprintf(stderr, "[ERROR] Cannot initialize framing reader\n");
        goto cleanup;
    }

    char *request_line = malloc(MAX_REQ_LINE + 1);

    if (request_line == NULL) {
        perror("malloc request_line");
        framing_reader_destroy(&reader);
        goto cleanup;
    }

    while (1) {
        size_t line_len = 0;

        int rc = framing_read_line(
            &reader,
            request_line,
            MAX_REQ_LINE + 1,
            &line_len
        );

        if (rc == 0) {
            break;
        }

        if (rc == -2) {
            fprintf(stderr, "[ERROR] Request line too large\n");
            break;
        }

        if (rc == -3) {
            fprintf(stderr, "[ERROR] Client disconnected mid-request\n");
            break;
        }

        if (rc < 0) {
            perror("framing_read_line");
            break;
        }

        request_line[line_len] = '\0';

        printf("[RECV] %s:%u (%zu bytes)\n",
               client->client_ip,
               client->client_port,
               line_len);
        log_traffic("CLIENT->SERVER", client, request_line, line_len);

        cJSON *root = NULL;
        ProtoRequest request;

        if (proto_parse_request(request_line, &root, &request) < 0) {
            fprintf(stderr, "[ERROR] Invalid JSON request envelope\n");
            break;
        }

        /*
         * Chuyển request đến Dispatcher.
         * Dispatcher gọi handler tương ứng và tạo response.
         */
        cJSON *response = dispatcher_dispatch(
            &client->session,
            &request
        );

        /*
         * Dispatcher đã xử lý xong nên có thể giải phóng
         * JSON request gốc.
         */
        cJSON_Delete(root);

        if (response == NULL) {
            fprintf(stderr, "[ERROR] Dispatcher returned NULL\n");
            break;
        }

        char *response_line = proto_serialize(response);
        cJSON_Delete(response);

        if (response_line == NULL) {
            fprintf(stderr, "[ERROR] Cannot serialize response\n");
            break;
        }

        size_t response_len = strlen(response_line);

        if (response_len > MAX_RESP_LINE) {
            fprintf(stderr, "[ERROR] Response line too large\n");
            free(response_line);
            break;
        }

        log_traffic("SERVER->CLIENT", client, response_line, response_len);

        int send_rc = framing_send_line(
            client_fd,
            response_line,
            response_len
        );

        free(response_line);

        if (send_rc < 0) {
            perror("framing_send_line");
            break;
        }

        printf("[SEND] %s:%u response sent\n",
               client->client_ip,
               client->client_port);
    }

    free(request_line);
    framing_reader_destroy(&reader);

cleanup:
    printf("[DISCONNECT] %s:%u (fd=%d)\n",
           client->client_ip,
           client->client_port,
           client_fd);

    session_close(&client->session);
    close(client_fd);
    free(client);

    return NULL;
}
