#include "handlers_booking.h"

#include <stdint.h>
#include <time.h>
#include <string.h>

#include "../src/services.h"
#include "../common/protocol.h"
#include "dispatcher.h"

/*
 * Đọc ID từ JSON.
 * ID phải là số nguyên dương và nằm trong giới hạn int64_t.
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

    const cJSON *item = cJSON_GetObjectItemCaseSensitive(data, field);

    if (!cJSON_IsNumber(item)) {
        return false;
    }

    double value = item->valuedouble;

    /* Đồng thời loại NaN, vô cực và số âm. */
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

/* Ánh xạ lỗi đặt lịch từ Services sang Protocol. */
static int map_book_error(int rc, const char **out_message)
{
    switch (rc) {
        case ERR_SLOT_NOT_FOUND:
            *out_message = "Slot not found";
            return PROTO_NOT_FOUND;

        case ERR_SLOT_FULL:
        case ERR_FULL:
            *out_message = "Slot is full";
            return PROTO_SLOT_FULL;

        case ERR_ALREADY_BOOKED:
            *out_message = "Student already booked this slot";
            return PROTO_ALREADY_BOOKED;

        case ERR_STUDENT_OVERLAP:
            *out_message = "Booking overlaps with another schedule";
            return PROTO_BOOKING_OVERLAP;

        case ERR_MODE_NOT_ALLOWED:
            *out_message = "Booking mode is not allowed";
            return PROTO_MODE_NOT_ALLOWED;

        case ERR_TIME_IN_PAST:
            *out_message = "Slot booking time has passed";
            return PROTO_TIME_IN_PAST;

        case ERR_FORBIDDEN:
        case ERR_INVALID_AUTH:
            *out_message = "Permission denied";
            return PROTO_FORBIDDEN;

        case ERR_INVALID_FIELD:
            *out_message = "Invalid booking fields";
            return PROTO_BAD_REQUEST;

        case ERR_INTERNAL:
        default:
            *out_message = "Internal server error";
            return PROTO_INTERNAL_ERROR;
    }
}

/* Ánh xạ lỗi hủy lịch từ Services sang Protocol. */
static int map_cancel_error(int rc, const char **out_message)
{
    switch (rc) {
        case ERR_BOOKING_NOT_FOUND:
        case ERR_SLOT_NOT_FOUND:
            *out_message = "Booking not found";
            return PROTO_NOT_FOUND;

        case ERR_CANNOT_CANCEL:
            *out_message = "Booking can no longer be cancelled";
            return PROTO_TOO_LATE;

        case ERR_FORBIDDEN:
        case ERR_INVALID_AUTH:
            *out_message = "Permission denied";
            return PROTO_FORBIDDEN;

        case ERR_INVALID_FIELD:
            *out_message = "Invalid booking fields";
            return PROTO_BAD_REQUEST;

        case ERR_INTERNAL:
        default:
            *out_message = "Internal server error";
            return PROTO_INTERNAL_ERROR;
    }
}

int handle_book(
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

    int64_t slot_id;

    if (!get_positive_id(data, "slot_id", &slot_id)) {
        *out_message = "Missing or invalid slot_id";
        return PROTO_BAD_REQUEST;
    }

    const cJSON *mode_json =
        cJSON_GetObjectItemCaseSensitive(data, "mode");

    if (!cJSON_IsString(mode_json) ||
        mode_json->valuestring == NULL) {
        *out_message = "Missing or invalid booking mode";
        return PROTO_BAD_REQUEST;
    }

    BookingMode mode;

    if (strcmp(mode_json->valuestring, "individual") == 0) {
        mode = BOOKING_INDIVIDUAL;
    } else if (strcmp(mode_json->valuestring, "group") == 0) {
        mode = BOOKING_GROUP;
    } else {
        *out_message = "Invalid booking mode";
        return PROTO_BAD_REQUEST;
    }

    BookingId booking_id = 0;

    /*
     * Chỉ sử dụng user_id trong Session.
     * Không nhận student_id từ dữ liệu client gửi lên.
     */
    dispatcher_data_lock();

    int rc = book_slot(
        session->user_id,
        (SlotId)slot_id,
        mode,
        time(NULL),
        &booking_id
    );

    dispatcher_data_unlock();

    if (rc != ERR_SUCCESS) {
        return map_book_error(rc, out_message);
    }

    cJSON *result = cJSON_CreateObject();

    if (result == NULL ||
        cJSON_AddNumberToObject(
            result,
            "booking_id",
            (double)booking_id
        ) == NULL) {
        cJSON_Delete(result);
        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    *out_data = result;
    return PROTO_OK;
}

int handle_cancel(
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

    /*
     * Service kiểm tra booking có thuộc student đang đăng nhập
     * và có còn được phép hủy hay không.
     */
    dispatcher_data_lock();

    int rc = cancel_booking(
        session->user_id,
        (BookingId)booking_id,
        time(NULL)
    );

    dispatcher_data_unlock();

    if (rc != ERR_SUCCESS) {
        return map_cancel_error(rc, out_message);
    }

    cJSON *result = cJSON_CreateObject();

    if (result == NULL ||
        cJSON_AddNumberToObject(
            result,
            "booking_id",
            (double)booking_id
        ) == NULL) {
        cJSON_Delete(result);
        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    *out_data = result;
    return PROTO_OK;
}

static cJSON *cancellation_json(const CancellationView *view)
{
    const Booking *booking = &view->booking;
    cJSON *item = cJSON_CreateObject();

    if (item == NULL ||
        !cJSON_AddNumberToObject(item, "booking_id", (double)booking->id) ||
        !cJSON_AddNumberToObject(item, "slot_id", (double)booking->slot_id) ||
        !cJSON_AddNumberToObject(item, "student_id", (double)booking->student_id) ||
        !cJSON_AddStringToObject(item, "student_name", view->student_name) ||
        !cJSON_AddNumberToObject(item, "cancelled_at", (double)booking->cancelled_at)) {
        cJSON_Delete(item);
        return NULL;
    }

    bool has_times;
    if (booking->has_cancelled_slot_time) {
        has_times = cJSON_AddNumberToObject(item, "start_time", (double)booking->cancelled_slot_start) &&
                    cJSON_AddNumberToObject(item, "end_time", (double)booking->cancelled_slot_end);
    } else {
        has_times = cJSON_AddNullToObject(item, "start_time") &&
                    cJSON_AddNullToObject(item, "end_time");
    }

    if (!has_times) {
        cJSON_Delete(item);
        return NULL;
    }
    return item;
}

int handle_list_cancellations(
    Session *session,
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
)
{
    if (session == NULL || out_data == NULL || out_message == NULL ||
        !cJSON_IsObject(data)) {
        return PROTO_BAD_REQUEST;
    }

    *out_data = NULL;
    *out_message = NULL;
    CancellationView cancellations[LIST_MAX];
    size_t count;
    bool truncated;

    dispatcher_data_lock();
    int result = service_get_teacher_cancellations(
        session->user_id, cancellations, LIST_MAX, &count, &truncated
    );
    dispatcher_data_unlock();

    if (result != ERR_SUCCESS) {
        *out_message = "Cannot retrieve cancellations";
        return PROTO_INTERNAL_ERROR;
    }

    cJSON *response = cJSON_CreateObject();
    if (response == NULL) {
        return PROTO_INTERNAL_ERROR;
    }
    cJSON *items = cJSON_AddArrayToObject(response, "cancellations");
    if (items == NULL || !cJSON_AddBoolToObject(response, "truncated", truncated)) {
        cJSON_Delete(response);
        return PROTO_INTERNAL_ERROR;
    }

    for (size_t i = 0; i < count; i++) {
        cJSON *item = cancellation_json(&cancellations[i]);
        if (item == NULL || !cJSON_AddItemToArray(items, item)) {
            cJSON_Delete(item);
            cJSON_Delete(response);
            return PROTO_INTERNAL_ERROR;
        }
    }

    *out_data = response;
    return PROTO_OK;
}
