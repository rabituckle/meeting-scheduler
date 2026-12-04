#ifndef CLIENT_NET_H
#define CLIENT_NET_H

#include <cjson/cJSON.h>

typedef struct {
    int fd;
    void *reader;
    int connected;
} ClientConnection;

int client_connect(
    ClientConnection *connection,
    const char *host,
    const char *port
);

cJSON *client_send_request(
    ClientConnection *connection,
    const cJSON *request
);

void client_disconnect(ClientConnection *connection);

#endif
