#ifndef SERVER_HANDLERS_SLOTS_H
#define SERVER_HANDLERS_SLOTS_H

#include <cjson/cJSON.h>

#include "session.h"

int handle_list_slots(
    Session *session,
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
);

int handle_create_slot(
    Session *session,
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
);

int handle_edit_slot(
    Session *session,
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
);

#endif
