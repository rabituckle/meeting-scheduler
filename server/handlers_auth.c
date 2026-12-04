#include "handlers_auth.h"

#include <ctype.h>
#include <string.h>

#include "../src/services.h"
#include "dispatcher.h"

/* Kiểm tra username theo R2 */
static bool valid_username(const char *value)
{
    if (value == NULL) {
        return false;
    }

    size_t len = strlen(value);

    if (len < USERNAME_MIN || len > USERNAME_MAX) {
        return false;
    }

    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)value[i];

        if (!isalnum(c) && c != '_' && c != '.') {
            return false;
        }
    }

    return true;
}

/* Kiểm tra password theo R2 */
static bool valid_password(const char *value)
{
    if (value == NULL) {
        return false;
    }

    size_t len = strlen(value);

    return len >= PASSWORD_MIN && len <= PASSWORD_MAX;
}

int handle_register(
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
)
{
    if (data == NULL || out_data == NULL || out_message == NULL) {
        return PROTO_BAD_REQUEST;
    }

    const cJSON *username = cJSON_GetObjectItemCaseSensitive(data, "username");
    const cJSON *password = cJSON_GetObjectItemCaseSensitive(data, "password");
    const cJSON *name = cJSON_GetObjectItemCaseSensitive(data, "name");
    const cJSON *role_json = cJSON_GetObjectItemCaseSensitive(data, "role");

    if (!cJSON_IsString(username) ||
        !cJSON_IsString(password) ||
        !cJSON_IsString(name) ||
        !cJSON_IsString(role_json)) {
        *out_message = "Missing or invalid registration fields";
        return PROTO_BAD_REQUEST;
    }

    if (!valid_username(username->valuestring) ||
        !valid_password(password->valuestring) ||
        strlen(name->valuestring) < 1 ||
        strlen(name->valuestring) > DISPLAY_NAME_MAX) {
        *out_message = "Registration field out of range";
        return PROTO_BAD_REQUEST;
    }

    Role role;

    if (strcmp(role_json->valuestring, "student") == 0) {
        role = ROLE_STUDENT;
    } else if (strcmp(role_json->valuestring, "teacher") == 0) {
        role = ROLE_TEACHER;
    } else {
        *out_message = "Invalid role";
        return PROTO_BAD_REQUEST;
    }

    UserId user_id = 0;

    dispatcher_data_lock();

    int rc = register_user(
        username->valuestring,
        password->valuestring,
        name->valuestring,
        role,
        &user_id
    );

    dispatcher_data_unlock();

    if (rc == ERR_USER_EXISTS) {
        *out_message = "Username already exists";
        return PROTO_USERNAME_TAKEN;
    }

    if (rc == ERR_INVALID_FIELD) {
        *out_message = "Invalid registration fields";
        return PROTO_BAD_REQUEST;
    }

    if (rc != ERR_SUCCESS) {
        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    cJSON *result = cJSON_CreateObject();

    if (result == NULL ||
        cJSON_AddNumberToObject(result, "user_id", (double)user_id) == NULL) {
        cJSON_Delete(result);
        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    *out_data = result;
    return PROTO_OK;
}

int handle_login(
    Session *session,
    const cJSON *data,
    cJSON **out_data,
    const char **out_message
)
{
    if (session == NULL || data == NULL ||
        out_data == NULL || out_message == NULL) {
        return PROTO_BAD_REQUEST;
    }

    const cJSON *username = cJSON_GetObjectItemCaseSensitive(data, "username");
    const cJSON *password = cJSON_GetObjectItemCaseSensitive(data, "password");

    if (!cJSON_IsString(username) ||
        !cJSON_IsString(password)) {
        *out_message = "Missing or invalid login fields";
        return PROTO_BAD_REQUEST;
    }

    if (!valid_username(username->valuestring) ||
        !valid_password(password->valuestring)) {
        *out_message = "Invalid login fields";
        return PROTO_BAD_REQUEST;
    }

    User user = {0};

    dispatcher_data_lock();

    int rc = login_user(
        username->valuestring,
        password->valuestring,
        &user
    );

    dispatcher_data_unlock();

    if (rc == ERR_INVALID_AUTH) {
        *out_message = "Invalid username or password";
        return PROTO_BAD_CREDENTIALS;
    }

    if (rc != ERR_SUCCESS) {
        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    /*
     * Chỉ đăng ký session sau khi xác thực thành công.
     * session_login tự kiểm tra tài khoản đã hoạt động ở connection khác.
     */
    int session_rc = session_login(session, user.id, user.role);

    if (session_rc == SESSION_ALREADY_LOGGED_IN) {
        *out_message = "Account is already logged in";
        return PROTO_ALREADY_LOGGED_IN;
    }

    if (session_rc != SESSION_OK) {
        *out_message = "Cannot create session";
        return PROTO_INTERNAL_ERROR;
    }

    const char *role_text =
        user.role == ROLE_STUDENT ? "student" : "teacher";

    cJSON *result = cJSON_CreateObject();

    if (result == NULL ||
        cJSON_AddNumberToObject(result, "user_id", (double)user.id) == NULL ||
        cJSON_AddStringToObject(result, "username", user.username) == NULL ||
        cJSON_AddStringToObject(result, "name", user.name) == NULL ||
        cJSON_AddStringToObject(result, "role", role_text) == NULL) {
        cJSON_Delete(result);
        session_logout(session);
        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    *out_data = result;
    return PROTO_OK;
}

int handle_logout(
    Session *session,
    cJSON **out_data,
    const char **out_message
)
{
    if (session == NULL || out_data == NULL || out_message == NULL) {
        return PROTO_BAD_REQUEST;
    }

    session_logout(session);

    *out_data = cJSON_CreateObject();

    if (*out_data == NULL) {
        *out_message = "Internal server error";
        return PROTO_INTERNAL_ERROR;
    }

    return PROTO_OK;
}