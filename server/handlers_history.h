#ifndef SERVER_HANDLERS_HISTORY_H
#define SERVER_HANDLERS_HISTORY_H

#include <cjson/cJSON.h>
#include "session.h"

int handle_history(
    Session *session,
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
);

#endif
