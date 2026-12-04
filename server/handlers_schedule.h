#ifndef SERVER_HANDLERS_SCHEDULE_H
#define SERVER_HANDLERS_SCHEDULE_H

#include <cjson/cJSON.h>
#include "session.h"

int handle_view_week(
    Session *session,
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
);

int handle_view_day(
    Session *session,
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
);

#endif