#include "handlers_schedule.h"

#include <stdint.h>
#include <time.h>

#include "../src/services.h"
#include "../src/models.h"
#include "../common/protocol.h"
#include "dispatcher.h"

/*
 * Đọc Unix timestamp nguyên không âm từ JSON.
 */
static bool get_timestamp(
    const cJSON *data,
    const char *field,
    time_t *out_time
)
{
    if (data == NULL || field == NULL || out_time == NULL) {
        return false;
    }

    const cJSON *item =
        cJSON_GetObjectItemCaseSensitive(data, field);

    if (!cJSON_IsNumber(item)) {
        return false;
    }

    double value = item->valuedouble;

    if (!(value >= 0.0) ||
        !(value < 9223372036854775808.0)) {
        return false;
    }

    int64_t timestamp = (int64_t)value;

    if ((double)timestamp != value) {
        return false;
    }

    *out_time = (time_t)timestamp;

    if ((int64_t)*out_time != timestamp) {
        return false;
    }

    return true;
}

static const char *slot_type_name(SlotType type)
{
    switch (type) {
        case SLOT_INDIVIDUAL:
            return "individual";

        case SLOT_GROUP:
            return "group";

        case SLOT_BOTH:
            return "both";

        default:
            return "unknown";
    }
}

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

int handle_view_week(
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

    time_t start_time;
    time_t end_time;

    if (!get_timestamp(data, "start_time", &start_time) ||
        !get_timestamp(data, "end_time", &end_time)) {
        *out_message = "Missing or invalid start_time/end_time";
        return PROTO_BAD_REQUEST;
    }

    if (start_time >= end_time) {
        *out_message = "Invalid schedule time range";
        return PROTO_BAD_REQUEST;
    }

    StudentBookingView bookings[SERVICE_MAX_BOOKINGS];
    size_t booking_count = 0;

    dispatcher_data_lock();

    int rc = service_get_student_schedule(
        session->user_id,
        start_time,
        end_time,
        bookings,
        SERVICE_MAX_BOOKINGS,
        &booking_count
    );

    dispatcher_data_unlock();

    if (rc != ERR_SUCCESS) {
        switch (rc) {
            case ERR_INVALID_TIME:
            case ERR_INVALID_FIELD:
                *out_message = "Invalid schedule time range";
                return PROTO_BAD_REQUEST;

            case ERR_FORBIDDEN:
            case ERR_INVALID_AUTH:
                *out_message = "Permission denied";
                return PROTO_FORBIDDEN;

            case ERR_USER_NOT_FOUND:
                *out_message = "Student not found";
                return PROTO_NOT_FOUND;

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

    for (size_t i = 0; i < booking_count; i++) {
        const StudentBookingView *view = &bookings[i];

        cJSON *item = cJSON_CreateObject();

        if (item == NULL ||
            cJSON_AddNumberToObject(
                item, "booking_id", (double)view->booking.id
            ) == NULL ||
            cJSON_AddNumberToObject(
                item, "slot_id", (double)view->slot.id
            ) == NULL ||
            cJSON_AddStringToObject(
                item, "teacher_name", view->teacher_name
            ) == NULL ||
            cJSON_AddNumberToObject(
                item, "start_time", (double)view->slot.start_time
            ) == NULL ||
            cJSON_AddNumberToObject(
                item, "end_time", (double)view->slot.end_time
            ) == NULL ||
            cJSON_AddStringToObject(
                item, "slot_type", slot_type_name(view->slot.type)
            ) == NULL ||
            cJSON_AddStringToObject(
                item, "mode", booking_mode_name(view->booking.mode)
            ) == NULL) {
            cJSON_Delete(item);
            cJSON_Delete(result);
            cJSON_Delete(items);
            *out_message = "Internal server error";
            return PROTO_INTERNAL_ERROR;
        }

        cJSON_AddItemToArray(items, item);
    }

    if (cJSON_AddNumberToObject(
            result, "count", (double)booking_count
        ) == NULL) {
        cJSON_Delete(result);
        cJSON_Delete(items);
        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    cJSON_AddItemToObject(result, "bookings", items);

    *out_data = result;
    return PROTO_OK;
}

/*
 * VIEW_DAY:
 * Giáo viên xem các slot và booking đang hoạt động
 * trong khoảng [start_time, end_time).
 */
int handle_view_day(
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

    time_t start_time;
    time_t end_time;

    if (!get_timestamp(data, "start_time", &start_time) ||
        !get_timestamp(data, "end_time", &end_time)) {
        *out_message = "Missing or invalid start_time/end_time";
        return PROTO_BAD_REQUEST;
    }

    if (start_time >= end_time) {
        *out_message = "Invalid schedule time range";
        return PROTO_BAD_REQUEST;
    }

    TeacherSlotView slots[SERVICE_MAX_SLOTS];
    size_t slot_count = 0;

    dispatcher_data_lock();

    int rc = service_get_teacher_schedule(
        session->user_id,
        start_time,
        end_time,
        slots,
        SERVICE_MAX_SLOTS,
        &slot_count
    );

    dispatcher_data_unlock();

    if (rc != ERR_SUCCESS) {
        switch (rc) {
            case ERR_INVALID_TIME:
            case ERR_INVALID_FIELD:
                *out_message = "Invalid schedule time range";
                return PROTO_BAD_REQUEST;

            case ERR_FORBIDDEN:
            case ERR_INVALID_AUTH:
                *out_message = "Permission denied";
                return PROTO_FORBIDDEN;

            case ERR_USER_NOT_FOUND:
                *out_message = "Teacher not found";
                return PROTO_NOT_FOUND;

            case ERR_FULL:
                *out_message = "Too many slots";
                return PROTO_INTERNAL_ERROR;

            default:
                *out_message = "Internal server error";
                return PROTO_INTERNAL_ERROR;
        }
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
        const TeacherSlotView *view = &slots[i];

        SlotBookingView bookings[SERVICE_MAX_BOOKINGS];
        size_t booking_count = 0;

        dispatcher_data_lock();

        rc = service_get_slot_bookings(
            session->user_id,
            view->slot.id,
            bookings,
            SERVICE_MAX_BOOKINGS,
            &booking_count
        );

        dispatcher_data_unlock();

        if (rc != ERR_SUCCESS) {
            cJSON_Delete(result);
            cJSON_Delete(slot_array);

            switch (rc) {
                case ERR_SLOT_NOT_FOUND:
                    *out_message = "Slot not found";
                    return PROTO_NOT_FOUND;

                case ERR_FORBIDDEN:
                case ERR_INVALID_AUTH:
                    *out_message = "Permission denied";
                    return PROTO_FORBIDDEN;

                default:
                    *out_message = "Failed to retrieve slot bookings";
                    return PROTO_INTERNAL_ERROR;
            }
        }

        cJSON *slot_item = cJSON_CreateObject();
        cJSON *booking_array = cJSON_CreateArray();

        if (slot_item == NULL || booking_array == NULL) {
            cJSON_Delete(slot_item);
            cJSON_Delete(booking_array);
            cJSON_Delete(result);
            cJSON_Delete(slot_array);

            *out_message = "Internal server error";
            return PROTO_INTERNAL_ERROR;
        }

        if (cJSON_AddNumberToObject(
                slot_item,
                "slot_id",
                (double)view->slot.id
            ) == NULL ||
            cJSON_AddNumberToObject(
                slot_item,
                "start_time",
                (double)view->slot.start_time
            ) == NULL ||
            cJSON_AddNumberToObject(
                slot_item,
                "end_time",
                (double)view->slot.end_time
            ) == NULL ||
            cJSON_AddStringToObject(
                slot_item,
                "type",
                slot_type_name(view->slot.type)
            ) == NULL ||
            cJSON_AddNumberToObject(
                slot_item,
                "max_size",
                view->slot.max_size
            ) == NULL ||
            cJSON_AddNumberToObject(
                slot_item,
                "active_count",
                view->active_count
            ) == NULL) {
            cJSON_Delete(slot_item);
            cJSON_Delete(booking_array);
            cJSON_Delete(result);
            cJSON_Delete(slot_array);

            *out_message = "Internal server error";
            return PROTO_INTERNAL_ERROR;
        }

        for (size_t j = 0; j < booking_count; j++) {
            const SlotBookingView *booking = &bookings[j];

            cJSON *booking_item = cJSON_CreateObject();

            if (booking_item == NULL) {
                cJSON_Delete(slot_item);
                cJSON_Delete(booking_array);
                cJSON_Delete(result);
                cJSON_Delete(slot_array);

                *out_message = "Internal server error";
                return PROTO_INTERNAL_ERROR;
            }

            if (cJSON_AddNumberToObject(
                    booking_item,
                    "booking_id",
                    (double)booking->booking.id
                ) == NULL ||
                cJSON_AddNumberToObject(
                    booking_item,
                    "student_id",
                    (double)booking->student.id
                ) == NULL ||
                cJSON_AddStringToObject(
                    booking_item,
                    "student_name",
                    booking->student.name
                ) == NULL ||
                cJSON_AddStringToObject(
                    booking_item,
                    "mode",
                    booking_mode_name(booking->booking.mode)
                ) == NULL ||
                cJSON_AddBoolToObject(
                    booking_item,
                    "has_minutes",
                    booking->has_minutes
                ) == NULL) {
                cJSON_Delete(booking_item);
                cJSON_Delete(slot_item);
                cJSON_Delete(booking_array);
                cJSON_Delete(result);
                cJSON_Delete(slot_array);

                *out_message = "Internal server error";
                return PROTO_INTERNAL_ERROR;
            }

            if (booking->has_minutes) {
                if (cJSON_AddStringToObject(
                        booking_item,
                        "minutes",
                        booking->minutes.content
                    ) == NULL ||
                    cJSON_AddNumberToObject(
                        booking_item,
                        "minutes_updated_at",
                        (double)booking->minutes.updated_at
                    ) == NULL) {
                    cJSON_Delete(booking_item);
                    cJSON_Delete(slot_item);
                    cJSON_Delete(booking_array);
                    cJSON_Delete(result);
                    cJSON_Delete(slot_array);

                    *out_message = "Internal server error";
                    return PROTO_INTERNAL_ERROR;
                }
            }

            cJSON_AddItemToArray(booking_array, booking_item);
        }

        cJSON_AddItemToObject(
            slot_item,
            "bookings",
            booking_array
        );

        cJSON_AddItemToArray(slot_array, slot_item);
    }

    if (cJSON_AddNumberToObject(
            result,
            "count",
            (double)slot_count
        ) == NULL) {
        cJSON_Delete(result);
        cJSON_Delete(slot_array);

        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    cJSON_AddItemToObject(result, "slots", slot_array);

    *out_data = result;

    return PROTO_OK;
}