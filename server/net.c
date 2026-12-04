
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "net.h"
#include "dispatcher.h"

#include "../common/protocol.h"
#include "../common/framing.h"
#include "../common/protocol_json.h"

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
