#ifndef SERVER_HANDLERS_MINUTES_H
#define SERVER_HANDLERS_MINUTES_H

#include <cjson/cJSON.h>
#include "session.h"

int handle_add_minutes(
    Session *session,
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
);

#endif