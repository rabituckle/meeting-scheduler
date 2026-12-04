#include "handlers_history.h"

#include <time.h>
#include <stdint.h>
#include <stddef.h>

#include "../src/services.h"
#include "../src/models.h"
#include "../common/protocol.h"
#include "dispatcher.h"

static const char *booking_mode_name(BookingMode mode)
{
    switch (mode) {
        case BOOKING_INDIVIDUAL:
            return "individual";

        case BOOKING_GROUP:
            return "group";

        default:
            return "unknown";
    }
}

static int add_history_item(
    cJSON *array,
    const TeacherHistoryView *item
)
{
    cJSON *entry = cJSON_CreateObject();

    if (entry == NULL) {
        return 0;
    }

    if (cJSON_AddNumberToObject(
            entry,
            "booking_id",
            (double)item->booking.id
        ) == NULL ||
        cJSON_AddNumberToObject(
            entry,
            "slot_id",
            (double)item->slot.id
        ) == NULL ||
        cJSON_AddStringToObject(
            entry,
            "student_name",
            item->student.name
        ) == NULL ||
        cJSON_AddStringToObject(
            entry,
            "student_username",
            item->student.username
        ) == NULL ||
        cJSON_AddStringToObject(
            entry,
            "mode",
            booking_mode_name(item->booking.mode)
        ) == NULL ||
        cJSON_AddNumberToObject(
            entry,
            "start_time",
            (double)item->slot.start_time
        ) == NULL ||
        cJSON_AddNumberToObject(
            entry,
            "end_time",
            (double)item->slot.end_time
        ) == NULL ||
        cJSON_AddBoolToObject(
            entry,
            "has_minutes",
            item->has_minutes
        ) == NULL) {
        cJSON_Delete(entry);
        return 0;
    }

    if (item->has_minutes) {
        if (cJSON_AddStringToObject(
                entry,
                "minutes",
                item->minutes.content
            ) == NULL ||
            cJSON_AddNumberToObject(
                entry,
                "minutes_updated_at",
                (double)item->minutes.updated_at
            ) == NULL) {
            cJSON_Delete(entry);
            return 0;
        }
    }

    if (!cJSON_AddItemToArray(array, entry)) {
        cJSON_Delete(entry);
        return 0;
    }

    return 1;
}

int handle_history(
    Session *session,
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
)
{
    (void)data;

    if (session == NULL ||
        out_data == NULL ||
        out_message == NULL) {
        return PROTO_BAD_REQUEST;
    }

    *out_data = NULL;
    *out_message = NULL;

    TeacherHistoryView history[SERVICE_MAX_BOOKINGS];
    size_t count = 0;

    dispatcher_data_lock();

    int rc = service_get_teacher_history(
        session->user_id,
        time(NULL),
        history,
        SERVICE_MAX_BOOKINGS,
        &count
    );

    dispatcher_data_unlock();

    if (rc != ERR_SUCCESS) {
        switch (rc) {
            case ERR_INVALID_AUTH:
            case ERR_FORBIDDEN:
                *out_message = "Permission denied";
                return PROTO_FORBIDDEN;

            case ERR_FULL:
                *out_message = "History result is full";
                return PROTO_INTERNAL_ERROR;

            case ERR_INVALID_FIELD:
                *out_message = "Invalid request";
                return PROTO_BAD_REQUEST;

            default:
                *out_message = "Internal server error";
                return PROTO_INTERNAL_ERROR;
        }
    }

    cJSON *result = cJSON_CreateObject();
    cJSON *items = cJSON_CreateArray();

    if (result == NULL || items == NULL) {
        cJSON_Delete(result);
        cJSON_Delete(items);

        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    for (size_t i = 0; i < count; i++) {
        if (!add_history_item(items, &history[i])) {
            cJSON_Delete(result);
            cJSON_Delete(items);

            *out_message = "Internal server error";
            return PROTO_INTERNAL_ERROR;
        }
    }

    if (cJSON_AddNumberToObject(
            result,
            "count",
            (double)count
        ) == NULL ||
        !cJSON_AddItemToObject(result, "history", items)) {
        cJSON_Delete(result);
        cJSON_Delete(items);

        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    *out_data = result;
    return PROTO_OK;
}
