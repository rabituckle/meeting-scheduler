#include "handlers_slots.h"

#include <time.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>

#include "../src/services.h"
#include "dispatcher.h"

/* Chuyển loại slot sang chuỗi JSON */
static const char *slot_type_text(SlotType type)
{
    switch (type) {
        case SLOT_INDIVIDUAL:
            return "individual";

        case SLOT_GROUP:
            return "group";

        case SLOT_BOTH:
            return "both";

        default:
            return NULL;
    }
}

/* Chuyển chế độ booking sang chuỗi JSON */
static const char *booking_mode_text(BookingMode mode)
{
    switch (mode) {
        case BOOKING_INDIVIDUAL:
            return "individual";

        case BOOKING_GROUP:
            return "group";

        default:
            return NULL;
    }
}

int handle_list_slots(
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

    AvailableSlotView slots[SERVICE_MAX_SLOTS];
    size_t slot_count = 0;

    /*
     * Lấy danh sách slot còn chỗ.
     * Mutex bảo vệ Store và Services dùng chung.
     */
    dispatcher_data_lock();

    int rc = service_get_available_slots(
        time(NULL),
        slots,
        SERVICE_MAX_SLOTS,
        &slot_count
    );

    dispatcher_data_unlock();

    if (rc != ERR_SUCCESS) {
        *out_message = "Cannot retrieve available slots";
        return PROTO_INTERNAL_ERROR;
    }

    cJSON *result = cJSON_CreateObject();
    cJSON *slot_array = cJSON_CreateArray();

    if (result == NULL || slot_array == NULL) {
        cJSON_Delete(result);
        cJSON_Delete(slot_array);

        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    for (size_t i = 0; i < slot_count; i++) {
        const AvailableSlotView *view = &slots[i];

        /*
         * Giảng viên chỉ được xem slot do mình tạo.
         * Sinh viên có thể xem tất cả slot còn chỗ.
         */
        if (session_has_role(session, ROLE_TEACHER) &&
            view->slot.teacher_id != session->user_id) {
            continue;
        }

        const char *type = slot_type_text(view->slot.type);

        const char *locked_mode = view->mode_locked
            ? booking_mode_text(view->locked_mode)
            : NULL;

        if (type == NULL ||
            (view->mode_locked && locked_mode == NULL)) {
            cJSON_Delete(result);
            cJSON_Delete(slot_array);

            *out_message = "Invalid slot data";
            return PROTO_INTERNAL_ERROR;
        }

        cJSON *item = cJSON_CreateObject();

        if (item == NULL) {
            cJSON_Delete(result);
            cJSON_Delete(slot_array);

            *out_message = "Internal server error";
            return PROTO_INTERNAL_ERROR;
        }

        bool ok =
            cJSON_AddNumberToObject(
                item,
                "slot_id",
                (double)view->slot.id
            ) != NULL &&

            cJSON_AddStringToObject(
                item,
                "teacher_name",
                view->teacher_name
            ) != NULL &&

            cJSON_AddNumberToObject(
                item,
                "start_time",
                (double)view->slot.start_time
            ) != NULL &&

            cJSON_AddNumberToObject(
                item,
                "end_time",
                (double)view->slot.end_time
            ) != NULL &&

            cJSON_AddStringToObject(
                item,
                "type",
                type
            ) != NULL &&

            cJSON_AddNumberToObject(
                item,
                "max_size",
                view->slot.max_size
            ) != NULL &&

            cJSON_AddNumberToObject(
                item,
                "active_count",
                view->active_count
            ) != NULL &&

            cJSON_AddBoolToObject(
                item,
                "mode_locked",
                view->mode_locked
            ) != NULL;

        if (ok) {
            if (view->mode_locked) {
                ok = cJSON_AddStringToObject(
                    item,
                    "locked_mode",
                    locked_mode
                ) != NULL;
            } else {
                ok = cJSON_AddNullToObject(
                    item,
                    "locked_mode"
                ) != NULL;
            }
        }

        if (!ok || !cJSON_AddItemToArray(slot_array, item)) {
            cJSON_Delete(item);
            cJSON_Delete(result);
            cJSON_Delete(slot_array);

            *out_message = "Internal server error";
            return PROTO_INTERNAL_ERROR;
        }
    }

    if (!cJSON_AddItemToObject(result, "slots", slot_array)) {
        cJSON_Delete(result);
        cJSON_Delete(slot_array);

        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    *out_data = result;

    return PROTO_OK;
}

/*
 * Đọc số nguyên từ JSON và kiểm tra giới hạn.
 */
static bool get_integer(
    const cJSON *object,
    const char *key,
    int64_t min_value,
    int64_t max_value,
    int64_t *out
)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(
        object,
        key
    );

    if (!cJSON_IsNumber(item) || out == NULL) {
        return false;
    }

    double value = item->valuedouble;

    if (value < (double)min_value ||
        value > (double)max_value) {
        return false;
    }

    if (value != (double)(int64_t)value) {
        return false;
    }

    *out = (int64_t)value;
    return true;
}

/*
 * Chuyển chuỗi JSON sang SlotType.
 */
static bool parse_slot_type(
    const char *value,
    SlotType *out_type
)
{
    if (value == NULL || out_type == NULL) {
        return false;
    }

    if (strcmp(value, "individual") == 0) {
        *out_type = SLOT_INDIVIDUAL;
        return true;
    }

    if (strcmp(value, "group") == 0) {
        *out_type = SLOT_GROUP;
        return true;
    }

    if (strcmp(value, "both") == 0) {
        *out_type = SLOT_BOTH;
        return true;
    }

    return false;
}

/*
 * CREATE_SLOT
 *
 * Giáo viên tạo một khung thời gian rảnh.
 */
int handle_create_slot(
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

    int64_t start_value;
    int64_t end_value;
    int64_t max_size_value;

    if (!get_integer(
            data,
            "start_time",
            0,
            INT64_MAX,
            &start_value
        ) ||
        !get_integer(
            data,
            "end_time",
            0,
            INT64_MAX,
            &end_value
        ) ||
        !get_integer(
            data,
            "max_size",
            1,
            INT_MAX,
            &max_size_value
        )) {
        *out_message = "Invalid slot fields";
        return PROTO_BAD_REQUEST;
    }

    /*
     * Kiểm tra time_t có biểu diễn được timestamp hay không.
     */
    time_t start_time = (time_t)start_value;
    time_t end_time = (time_t)end_value;

    if ((int64_t)start_time != start_value ||
        (int64_t)end_time != end_value) {
        *out_message = "Invalid timestamp";
        return PROTO_BAD_REQUEST;
    }

    /*
     * Đọc loại slot.
     */
    const cJSON *type_item = cJSON_GetObjectItemCaseSensitive(
        data,
        "type"
    );

    if (!cJSON_IsString(type_item)) {
        *out_message = "Invalid slot type";
        return PROTO_BAD_REQUEST;
    }

    SlotType type;

    if (!parse_slot_type(type_item->valuestring, &type)) {
        *out_message = "Unsupported slot type";
        return PROTO_BAD_REQUEST;
    }

    SlotId slot_id = 0;

    /*
     * Gọi Services.
     * Mutex bảo vệ Store dùng chung giữa các client.
     */
    dispatcher_data_lock();

    int rc = add_slot(
        session->user_id,
        start_time,
        end_time,
        type,
        (int)max_size_value,
        time(NULL),
        &slot_id
    );

    dispatcher_data_unlock();

    /*
     * Ánh xạ lỗi từ Services sang Protocol.
     */
    if (rc != ERR_SUCCESS) {
        switch (rc) {
            case ERR_INVALID_TIME:
                *out_message = "Start time must be before end time";
                return PROTO_BAD_REQUEST;

            case ERR_TIME_IN_PAST:
                *out_message = "Cannot create a slot in the past";
                return PROTO_TIME_IN_PAST;

            case ERR_SLOT_OVERLAP:
                *out_message = "Slot overlaps another slot";
                return PROTO_SLOT_OVERLAP;

            case ERR_INVALID_FIELD:
                *out_message = "Invalid slot capacity or type";
                return PROTO_BAD_REQUEST;

            case ERR_FORBIDDEN:
                *out_message = "Permission denied";
                return PROTO_FORBIDDEN;

            default:
                *out_message = "Cannot create slot";
                return PROTO_INTERNAL_ERROR;
        }
    }

    /*
     * Tạo JSON response.
     */
    cJSON *result = cJSON_CreateObject();

    if (result == NULL) {
        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    if (!cJSON_AddNumberToObject(
            result,
            "slot_id",
            (double)slot_id
        )) {
        cJSON_Delete(result);

        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    *out_data = result;

    return PROTO_OK;
}

/*
 * EDIT_SLOT
 *
 * Giáo viên chỉnh sửa một khung thời gian đã tạo.
 */
int handle_edit_slot(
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

    int64_t slot_id_value;
    int64_t start_value;
    int64_t end_value;
    int64_t max_size_value;

    if (!get_integer(
            data, "slot_id", 1, INT64_MAX, &slot_id_value
        ) ||
        !get_integer(
            data, "start_time", 0, INT64_MAX, &start_value
        ) ||
        !get_integer(
            data, "end_time", 0, INT64_MAX, &end_value
        ) ||
        !get_integer(
            data, "max_size", 1, INT_MAX, &max_size_value
        )) {
        *out_message = "Invalid slot fields";
        return PROTO_BAD_REQUEST;
    }

    time_t start_time = (time_t)start_value;
    time_t end_time = (time_t)end_value;

    if ((int64_t)start_time != start_value ||
        (int64_t)end_time != end_value) {
        *out_message = "Invalid timestamp";
        return PROTO_BAD_REQUEST;
    }

    const cJSON *type_item = cJSON_GetObjectItemCaseSensitive(
        data,
        "type"
    );

    if (!cJSON_IsString(type_item)) {
        *out_message = "Invalid slot type";
        return PROTO_BAD_REQUEST;
    }

    SlotType type;

    if (!parse_slot_type(type_item->valuestring, &type)) {
        *out_message = "Unsupported slot type";
        return PROTO_BAD_REQUEST;
    }

    dispatcher_data_lock();

    int rc = update_slot(
        session->user_id,
        (SlotId)slot_id_value,
        start_time,
        end_time,
        type,
        (int)max_size_value,
        time(NULL)
    );

    dispatcher_data_unlock();

    if (rc != ERR_SUCCESS) {
        switch (rc) {
            case ERR_SLOT_NOT_FOUND:
                *out_message = "Slot not found";
                return PROTO_NOT_FOUND;

            case ERR_FORBIDDEN:
                *out_message = "You do not own this slot";
                return PROTO_FORBIDDEN;

            case ERR_SLOT_BOOKED:
                *out_message = "Cannot edit a slot with active bookings";
                return PROTO_SLOT_HAS_BOOKINGS;

            case ERR_SLOT_OVERLAP:
                *out_message = "Slot overlaps another slot";
                return PROTO_SLOT_OVERLAP;

            case ERR_INVALID_TIME:
                *out_message = "Start time must be before end time";
                return PROTO_BAD_REQUEST;

            case ERR_TIME_IN_PAST:
                *out_message = "Cannot set a slot in the past";
                return PROTO_TIME_IN_PAST;

            case ERR_INVALID_FIELD:
                *out_message = "Invalid slot capacity or type";
                return PROTO_BAD_REQUEST;

            default:
                *out_message = "Cannot update slot";
                return PROTO_INTERNAL_ERROR;
        }
    }

    cJSON *result = cJSON_CreateObject();

    if (result == NULL) {
        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    if (!cJSON_AddNumberToObject(
            result,
            "slot_id",
            (double)slot_id_value
        )) {
        cJSON_Delete(result);

        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    *out_data = result;

    return PROTO_OK;
}