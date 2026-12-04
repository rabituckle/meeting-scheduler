#ifndef SERVER_HANDLERS_AUTH_H
#define SERVER_HANDLERS_AUTH_H

#include <cjson/cJSON.h>

#include "session.h"

int handle_register(
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
);

int handle_login(
    Session *session,
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
);

int handle_logout(
    Session *session,
    cJSON **out_data,
    const char **out_message
);

#endif