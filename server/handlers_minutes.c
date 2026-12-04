#include "handlers_minutes.h"

#include <stdint.h>
#include <string.h>
#include <time.h>

#include "../src/services.h"
#include "../src/models.h"
#include "../common/protocol.h"
#include "dispatcher.h"

/*
 * Đọc ID nguyên dương từ JSON.
 */
static bool get_positive_id(
    const cJSON *data,
    const char *field,
    int64_t *out_id
)
{
    if (data == NULL || field == NULL || out_id == NULL) {
        return false;
    }

    const cJSON *item =
        cJSON_GetObjectItemCaseSensitive(data, field);

    if (!cJSON_IsNumber(item)) {
        return false;
    }

    double value = item->valuedouble;

    if (!(value >= 1.0) ||
        !(value < 9223372036854775808.0)) {
        return false;
    }

    int64_t id = (int64_t)value;

    if ((double)id != value) {
        return false;
    }

    *out_id = id;
    return true;
}

int handle_add_minutes(
    Session *session,
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
)
{
    if (session == NULL ||
        data == NULL ||
        out_data == NULL ||
        out_message == NULL ||
        !cJSON_IsObject(data)) {
        return PROTO_BAD_REQUEST;
    }

    *out_data = NULL;
    *out_message = NULL;

    int64_t booking_id;

    if (!get_positive_id(data, "booking_id", &booking_id)) {
        *out_message = "Missing or invalid booking_id";
        return PROTO_BAD_REQUEST;
    }

    const cJSON *content_json =
        cJSON_GetObjectItemCaseSensitive(data, "content");

    if (!cJSON_IsString(content_json) ||
        content_json->valuestring == NULL) {
        *out_message = "Missing or invalid minutes content";
        return PROTO_BAD_REQUEST;
    }

    const char *content = content_json->valuestring;

    /*
     * Kiểm tra độ dài trước khi gọi Services.
     * Service vẫn thực hiện valid_minutes_content()
     * để bảo vệ nghiệp vụ ở tầng Services.
     */
    if (strlen(content) >= MINUTES_LEN) {
        *out_message = "Minutes content is too long";
        return PROTO_BAD_REQUEST;
    }

    dispatcher_data_lock();

    int rc = add_minutes(
        session->user_id,
        (BookingId)booking_id,
        content,
        time(NULL)
    );

    dispatcher_data_unlock();

    if (rc != ERR_SUCCESS) {
        switch (rc) {
            case ERR_BOOKING_NOT_FOUND:
            case ERR_SLOT_NOT_FOUND:
                *out_message = "Active booking not found";
                return PROTO_NOT_FOUND;

            case ERR_FORBIDDEN:
            case ERR_INVALID_AUTH:
                *out_message = "Permission denied";
                return PROTO_FORBIDDEN;

            case ERR_MEETING_NOT_STARTED:
                *out_message = "Meeting has not started";
                return PROTO_MEETING_NOT_STARTED;

            case ERR_INVALID_FIELD:
                *out_message = "Invalid minutes content";
                return PROTO_BAD_REQUEST;

            case ERR_INTERNAL:
            default:
                *out_message = "Internal server error";
                return PROTO_INTERNAL_ERROR;
        }
    }

    cJSON *result = cJSON_CreateObject();

    if (result == NULL ||
        cJSON_AddNumberToObject(
            result,
            "booking_id",
            (double)booking_id
        ) == NULL ||
        cJSON_AddBoolToObject(
            result,
            "saved",
            true
        ) == NULL) {
        cJSON_Delete(result);
        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    *out_data = result;
    return PROTO_OK;
}