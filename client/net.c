#define _POSIX_C_SOURCE 200112L
#include "net.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <netdb.h>
#include <sys/socket.h>

#include "common/framing.h"
#include "common/protocol.h"
#include "common/protocol_json.h"

int client_connect(
    ClientConnection *connection,
    const char *host,
    const char *port
) {
    if (connection == NULL || host == NULL || port == NULL) {
        return -1;
    }

    connection->fd = -1;
    connection->reader = NULL;
    connection->connected = 0;

    struct addrinfo hints;
    struct addrinfo *result = NULL;
    struct addrinfo *rp = NULL;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    int status = getaddrinfo(host, port, &hints, &result);

    if (status != 0) {
        fprintf(stderr, "Address lookup failed: %s\n",
                gai_strerror(status));
        return -1;
    }

    int fd = -1;

    for (rp = result; rp != NULL; rp = rp->ai_next) {
        fd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);

        if (fd == -1) {
            continue;
        }

        if (connect(fd, rp->ai_addr, rp->ai_addrlen) == 0) {
            break;
        }

        close(fd);
        fd = -1;
    }

    freeaddrinfo(result);

    if (fd == -1) {
        perror("Unable to connect to server");
        return -1;
    }

    FramingReader *reader = malloc(sizeof(FramingReader));

    if (reader == NULL) {
        close(fd);
        return -1;
    }

    if (framing_reader_init(reader, fd, MAX_RESP_LINE) != 0) {
        fprintf(stderr, "Unable to initialize response reader.\n");
        free(reader);
        close(fd);
        return -1;
    }

    connection->fd = fd;
    connection->reader = reader;
    connection->connected = 1;

    return 0;
}

cJSON *client_send_request(
    ClientConnection *connection,
    const cJSON *request
) {
    if (connection == NULL ||
        !connection->connected ||
        request == NULL) {
        return NULL;
    }

    char *json = proto_serialize(request);

    if (json == NULL) {
        fprintf(stderr, "Unable to serialize request.\n");
        return NULL;
    }

    size_t json_len = strlen(json);

    if (json_len > MAX_REQ_LINE) {
        fprintf(stderr, "Request exceeds maximum size.\n");
        free(json);
        return NULL;
    }

    if (framing_send_line(connection->fd, json, json_len) != 0) {
        perror("Failed to send request");
        free(json);
        return NULL;
    }

    free(json);

    char *response_line = malloc(MAX_RESP_LINE + 1);

    if (response_line == NULL) {
        return NULL;
    }

    size_t response_len = 0;

    FramingReader *reader = (FramingReader *)connection->reader;

    int result = framing_read_line(
        reader,
        response_line,
        MAX_RESP_LINE + 1,
        &response_len
    );

    if (result != 1) {
        if (result == 0) {
            fprintf(stderr, "Server closed the connection.\n");
        } else if (result == -2) {
            fprintf(stderr, "Response exceeds maximum size.\n");
        } else {
            fprintf(stderr, "Failed to receive response (code=%d).\n",
                    result);
        }

        free(response_line);
        return NULL;
    }

    response_line[response_len] = '\0';

    cJSON *response = cJSON_Parse(response_line);

    if (response == NULL) {
        fprintf(stderr, "Server returned invalid JSON.\n");
    }

    free(response_line);

    return response;
}

void client_disconnect(ClientConnection *connection) {
    if (connection == NULL) {
        return;
    }

    if (connection->reader != NULL) {
        FramingReader *reader = (FramingReader *)connection->reader;
        framing_reader_destroy(reader);
        free(reader);
        connection->reader = NULL;
    }

    if (connection->fd >= 0) {
        close(connection->fd);
        connection->fd = -1;
    }

    connection->connected = 0;
}
