#include "handlers_slots.h"

#include <time.h>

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
