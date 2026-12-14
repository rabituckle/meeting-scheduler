#include "dispatcher.h"

#include <pthread.h>
#include <string.h>

#include "../common/protocol.h"
#include "handlers_auth.h"
#include "handlers_slots.h"
#include "handlers_booking.h"
#include "handlers_schedule.h"
#include "handlers_minutes.h"
#include "handlers_history.h"

/*
 * Bảo vệ Store và Services dùng chung giữa các client threads.
 * Không giữ khóa trong lúc recv() hoặc send().
 */
static pthread_mutex_t data_mutex = PTHREAD_MUTEX_INITIALIZER;

void dispatcher_data_lock(void)
{
    pthread_mutex_lock(&data_mutex);
}

void dispatcher_data_unlock(void)
{
    pthread_mutex_unlock(&data_mutex);
}

typedef enum {
    CMD_UNKNOWN = 0,
    CMD_REGISTER,
    CMD_LOGIN,
    CMD_LOGOUT,
    CMD_LIST_SLOTS,
    CMD_BOOK,
    CMD_CANCEL,
    CMD_VIEW_WEEK,
    CMD_CREATE_SLOT,
    CMD_EDIT_SLOT,
    CMD_VIEW_DAY,
    CMD_ADD_MINUTES,
    CMD_HISTORY,
    CMD_LIST_CANCELLATIONS
} Command;

static Command find_command(const char *type)
{
    if (type == NULL) return CMD_UNKNOWN;

    if (strcmp(type, "REGISTER") == 0) return CMD_REGISTER;
    if (strcmp(type, "LOGIN") == 0) return CMD_LOGIN;
    if (strcmp(type, "LOGOUT") == 0) return CMD_LOGOUT;
    if (strcmp(type, "LIST_SLOTS") == 0) return CMD_LIST_SLOTS;
    if (strcmp(type, "BOOK") == 0) return CMD_BOOK;
    if (strcmp(type, "CANCEL") == 0) return CMD_CANCEL;
    if (strcmp(type, "VIEW_WEEK") == 0) return CMD_VIEW_WEEK;
    if (strcmp(type, "CREATE_SLOT") == 0) return CMD_CREATE_SLOT;
    if (strcmp(type, "EDIT_SLOT") == 0) return CMD_EDIT_SLOT;
    if (strcmp(type, "VIEW_DAY") == 0) return CMD_VIEW_DAY;
    if (strcmp(type, "ADD_MINUTES") == 0) return CMD_ADD_MINUTES;
    if (strcmp(type, "HISTORY") == 0) return CMD_HISTORY;
    if (strcmp(type, "LIST_CANCELLATIONS") == 0) return CMD_LIST_CANCELLATIONS;

    return CMD_UNKNOWN;
}

/* Kiểm tra state và role theo bảng 4.5 của design.md */
static int check_access(Session *session, Command command)
{
    if (session == NULL || session->state == SESSION_CLOSED) {
        return PROTO_WRONG_STATE;
    }

    if (command == CMD_REGISTER || command == CMD_LOGIN) {
        return session->state == SESSION_CONNECTED
            ? PROTO_OK
            : PROTO_WRONG_STATE;
    }

    if (command == CMD_LOGOUT) {
        return session_is_authenticated(session)
            ? PROTO_OK
            : PROTO_WRONG_STATE;
    }

    if (session->state == SESSION_CONNECTED) {
        return PROTO_WRONG_STATE;
    }

    switch (command) {
        case CMD_LIST_SLOTS:
            return PROTO_OK;

        case CMD_BOOK:
        case CMD_CANCEL:
        case CMD_VIEW_WEEK:
            return session_has_role(session, ROLE_STUDENT)
                ? PROTO_OK
                : PROTO_FORBIDDEN;

        case CMD_CREATE_SLOT:
        case CMD_EDIT_SLOT:
        case CMD_VIEW_DAY:
        case CMD_ADD_MINUTES:
        case CMD_HISTORY:
        case CMD_LIST_CANCELLATIONS:
            return session_has_role(session, ROLE_TEACHER)
                ? PROTO_OK
                : PROTO_FORBIDDEN;

        default:
            return PROTO_BAD_REQUEST;
    }
}

static cJSON *make_error(
    const char *type,
    int req_id,
    int code,
    const char *message
)
{
    return proto_create_error(type, req_id, code, message);
}

cJSON *dispatcher_dispatch(
    Session *session,
    const ProtoRequest *request
)
{
    if (session == NULL || request == NULL ||
        request->type == NULL || request->data == NULL) {
        return NULL;
    }

    Command command = find_command(request->type);

    /* Bước 3: command không tồn tại */
    if (command == CMD_UNKNOWN) {
        return make_error(
            request->type,
            request->req_id,
            PROTO_BAD_REQUEST,
            "Unknown command"
        );
    }

    /* Bước 4: kiểm tra session state và role */
    int access_code = check_access(session, command);

    if (access_code != PROTO_OK) {
        const char *message =
            access_code == PROTO_WRONG_STATE
                ? "Invalid session state"
                : "Permission denied";

        return make_error(
            request->type,
            request->req_id,
            access_code,
            message
        );
    }

    /* Bước 5 và 6: xử lý handler */
    cJSON *response_data = NULL;
    const char *error_message = NULL;
    int code = PROTO_INTERNAL_ERROR;

    switch (command) {
        case CMD_REGISTER:
            code = handle_register(
                request->data,
                &response_data,
                &error_message
            );
            break;

        case CMD_LOGIN:
            code = handle_login(
                session,
                request->data,
                &response_data,
                &error_message
            );
            break;

        case CMD_LOGOUT:
            code = handle_logout(
                session,
                &response_data,
                &error_message
            );
            break;
        case CMD_LIST_SLOTS:
            code = handle_list_slots(
                session,
                request->data,
                &response_data,
                &error_message
            );
            break;

        case CMD_BOOK:
            code = handle_book(
                session,
                request->data,
                &response_data,
                &error_message
            );
            break;

        case CMD_CANCEL:
            code = handle_cancel(
                session,
                request->data,
                &response_data,
                &error_message
            );
            break;

        case CMD_VIEW_WEEK:
            code = handle_view_week(
                session,
                request->data,
                &response_data,
                &error_message
            );
            break;
        case CMD_CREATE_SLOT:
            code = handle_create_slot(
                session,
                request->data,
                &response_data,
                &error_message
            );
            break;
        case CMD_EDIT_SLOT:
            code = handle_edit_slot(
                session,
                request->data,
                &response_data,
                &error_message
            );
            break; 
        case CMD_VIEW_DAY:
            code = handle_view_day(
                session,
                request->data,
                &response_data,
                &error_message
            );
            break; 
        case CMD_ADD_MINUTES:
            code = handle_add_minutes(
                session,
                request->data,
                &response_data,
                &error_message
            );
            break;
        case CMD_LIST_CANCELLATIONS:
            code = handle_list_cancellations(
                session,
                request->data,
                &response_data,
                &error_message
            );
            break;
        case CMD_HISTORY:
            code = handle_history(
                session,
                request->data,
                &response_data,
                &error_message
            );
            break;
        default:
            /*
             * Các handler nghiệp vụ sẽ được triển khai ở CP8.
             * Command đã được nhận diện và kiểm tra quyền trước đó.
             */
            code = PROTO_INTERNAL_ERROR;
            error_message = "Command handler not implemented yet";
            break;
    }

    cJSON *response;

    if (code == PROTO_OK) {
        response = proto_create_response(
            request->type,
            request->req_id,
            code,
            response_data
        );
    } else {
        response = make_error(
            request->type,
            request->req_id,
            code,
            error_message != NULL
                ? error_message
                : "Request failed"
        );
    }

    cJSON_Delete(response_data);

    return response;
}