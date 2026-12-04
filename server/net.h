#ifndef SERVER_NET_H
#define SERVER_NET_H

#include <arpa/inet.h>

#include "session.h"

typedef struct {
    int client_fd;
    char client_ip[INET_ADDRSTRLEN];
    unsigned short client_port;

    Session session;
} ClientInfo;

void *handle_client(void *arg);

#endif