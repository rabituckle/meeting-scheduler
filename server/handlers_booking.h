#ifndef SERVER_HANDLERS_BOOKING_H
#define SERVER_HANDLERS_BOOKING_H

#include <cjson/cJSON.h>

#include "session.h"

int handle_book(
    Session *session,
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
);

int handle_cancel(
    Session *session,
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
);

int handle_list_cancellations(
    Session *session,
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
);

#endif
