#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <errno.h>

#include "common/protocol.h"
#include "net.h"

#define INPUT_LEN 256

static int next_req_id = 1;

static int read_input(const char *prompt, char *buffer, size_t size) {
    printf("%s", prompt);
    fflush(stdout);

    if (fgets(buffer, (int)size, stdin) == NULL) {
        return 0;
    }

    buffer[strcspn(buffer, "\n")] = '\0';

    /* Xóa phần còn lại nếu người dùng nhập quá dài. */
    if (strchr(buffer, '\0') != NULL &&
        strlen(buffer) == size - 1) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
    }

    return 1;
}

static cJSON *send_command(
    ClientConnection *connection,
    const char *type,
    cJSON *data
) {
    cJSON *request = cJSON_CreateObject();

    if (request == NULL) {
        cJSON_Delete(data);
        return NULL;
    }

    cJSON_AddStringToObject(request, "type", type);
    cJSON_AddNumberToObject(request, "req_id", next_req_id++);
    cJSON_AddItemToObject(
        request,
        "data",
        data != NULL ? data : cJSON_CreateObject()
    );

    cJSON *response = client_send_request(connection, request);
    cJSON_Delete(request);

    return response;
}

static int get_response_code(const cJSON *response) {
    const cJSON *code = cJSON_GetObjectItemCaseSensitive(
        response, "code"
    );

    if (!cJSON_IsNumber(code)) {
        return PROTO_INTERNAL_ERROR;
    }

    return code->valueint;
}

static void print_response_error(const cJSON *response) {
    const cJSON *data = cJSON_GetObjectItemCaseSensitive(
        response, "data"
    );

    const cJSON *message = cJSON_GetObjectItemCaseSensitive(
        data, "msg"
    );

    if (cJSON_IsString(message)) {
        printf("Error: %s\n", message->valuestring);
    } else {
        printf("Request failed (code=%d).\n",
               get_response_code(response));
    }
}

static int register_account(ClientConnection *connection) {
    char username[INPUT_LEN];
    char password[INPUT_LEN];
    char name[INPUT_LEN];
    char role_input[INPUT_LEN];

    printf("\n========== REGISTER ==========\n");

    if (!read_input("Username: ", username, sizeof(username)) ||
        !read_input("Password: ", password, sizeof(password)) ||
        !read_input("Full name: ", name, sizeof(name))) {
        return 0;
    }

    printf("Role:\n");
    printf("1. Student\n");
    printf("2. Teacher\n");

    if (!read_input("Choose role: ", role_input, sizeof(role_input))) {
        return 0;
    }

    const char *role = NULL;

    if (strcmp(role_input, "1") == 0) {
        role = "student";
    } else if (strcmp(role_input, "2") == 0) {
        role = "teacher";
    } else {
        printf("Invalid role selection.\n");
        return 0;
    }

    cJSON *data = cJSON_CreateObject();

    if (data == NULL) {
        return 0;
    }

    cJSON_AddStringToObject(data, "username", username);
    cJSON_AddStringToObject(data, "password", password);
    cJSON_AddStringToObject(data, "name", name);
    cJSON_AddStringToObject(data, "role", role);

    cJSON *response = send_command(connection, "REGISTER", data);

    if (response == NULL) {
        printf("No response from server.\n");
        return 0;
    }

    int code = get_response_code(response);

    if (code == PROTO_OK) {
        const cJSON *result = cJSON_GetObjectItemCaseSensitive(
            response, "data"
        );
        const cJSON *user_id = cJSON_GetObjectItemCaseSensitive(
            result, "user_id"
        );

        printf("Registration successful!\n");

        if (cJSON_IsNumber(user_id)) {
            printf("Your user ID: %lld\n",
                   (long long)user_id->valuedouble);
        }
    } else {
        print_response_error(response);
    }

    cJSON_Delete(response);
    return code == PROTO_OK;
}

static int login_account(
    ClientConnection *connection,
    char *role_out,
    size_t role_size
) {
    char username[INPUT_LEN];
    char password[INPUT_LEN];

    printf("\n========== LOGIN ==========\n");

    if (!read_input("Username: ", username, sizeof(username)) ||
        !read_input("Password: ", password, sizeof(password))) {
        return 0;
    }

    cJSON *data = cJSON_CreateObject();

    if (data == NULL) {
        return 0;
    }

    cJSON_AddStringToObject(data, "username", username);
    cJSON_AddStringToObject(data, "password", password);

    cJSON *response = send_command(connection, "LOGIN", data);

    if (response == NULL) {
        printf("No response from server.\n");
        return 0;
    }

    int code = get_response_code(response);

    if (code != PROTO_OK) {
        print_response_error(response);
        cJSON_Delete(response);
        return 0;
    }

    const cJSON *result = cJSON_GetObjectItemCaseSensitive(
        response, "data"
    );

    const cJSON *name = cJSON_GetObjectItemCaseSensitive(
        result, "name"
    );

    const cJSON *role = cJSON_GetObjectItemCaseSensitive(
        result, "role"
    );

    if (!cJSON_IsString(role) ||
        strlen(role->valuestring) >= role_size) {
        printf("Invalid login response from server.\n");
        cJSON_Delete(response);
        return 0;
    }

    snprintf(role_out, role_size, "%s", role->valuestring);

    printf("\nLogin successful!\n");

    if (cJSON_IsString(name)) {
        printf("Welcome, %s!\n", name->valuestring);
    }

    printf("Role: %s\n", role_out);

    cJSON_Delete(response);
    return 1;
}

static int logout_account(ClientConnection *connection) {
    cJSON *response = send_command(
        connection,
        "LOGOUT",
        cJSON_CreateObject()
    );

    if (response == NULL) {
        printf("No response from server.\n");
        return 0;
    }

    int code = get_response_code(response);

    if (code == PROTO_OK) {
        printf("Logged out successfully.\n");
    } else {
        print_response_error(response);
    }

    cJSON_Delete(response);
    return code == PROTO_OK;
}


static int read_int64(const char *prompt, int64_t *value) {
    char input[INPUT_LEN];

    if (!read_input(prompt, input, sizeof(input))) {
        return 0;
    }

    errno = 0;
    char *end = NULL;
    long long parsed = strtoll(input, &end, 10);

    if (errno != 0 || end == input || *end != '\0') {
        printf("Invalid number.\n");
        return 0;
    }

    *value = (int64_t)parsed;
    return 1;
}

static int parse_date(const char *input, time_t *timestamp) {
    int year, month, day;
    char extra;

    if (sscanf(input, "%d-%d-%d%c",
               &year, &month, &day, &extra) != 3) {
        return 0;
    }

    if (year < 1970 || month < 1 || month > 12 ||
        day < 1 || day > 31) {
        return 0;
    }

    struct tm value = {0};
    value.tm_year = year - 1900;
    value.tm_mon = month - 1;
    value.tm_mday = day;
    value.tm_isdst = -1;

    time_t result = mktime(&value);

    if (result == (time_t)-1) {
        return 0;
    }

    /* Kiểm tra ngày có hợp lệ thực sự, ví dụ không chấp nhận 2026-02-30. */
    struct tm check;
    if (localtime_r(&result, &check) == NULL ||
        check.tm_year != year - 1900 ||
        check.tm_mon != month - 1 ||
        check.tm_mday != day) {
        return 0;
    }

    *timestamp = result;
    return 1;
}

static void print_json_data(const cJSON *response) {
    const cJSON *data = cJSON_GetObjectItemCaseSensitive(
        response, "data"
    );

    if (data == NULL) {
        printf("{}\n");
        return;
    }

    char *formatted = cJSON_Print(data);

    if (formatted != NULL) {
        printf("%s\n", formatted);
        free(formatted);
    }
}

static void student_list_slots(ClientConnection *connection) {
    cJSON *response = send_command(
        connection, "LIST_SLOTS", cJSON_CreateObject()
    );

    if (response == NULL) {
        printf("No response from server.\n");
        return;
    }

    int code = get_response_code(response);

    if (code != PROTO_OK) {
        print_response_error(response);
        cJSON_Delete(response);
        return;
    }

    const cJSON *data = cJSON_GetObjectItemCaseSensitive(
        response, "data"
    );
    const cJSON *slots = cJSON_GetObjectItemCaseSensitive(
        data, "slots"
    );

    printf("\n========== AVAILABLE SLOTS ==========\n");

    if (!cJSON_IsArray(slots) || cJSON_GetArraySize(slots) == 0) {
        printf("No available slots.\n");
        cJSON_Delete(response);
        return;
    }

    const cJSON *slot;

    cJSON_ArrayForEach(slot, slots) {
        const cJSON *slot_id = cJSON_GetObjectItemCaseSensitive(
            slot, "slot_id"
        );
        const cJSON *teacher = cJSON_GetObjectItemCaseSensitive(
            slot, "teacher_name"
        );
        const cJSON *start = cJSON_GetObjectItemCaseSensitive(
            slot, "start_time"
        );
        const cJSON *end = cJSON_GetObjectItemCaseSensitive(
            slot, "end_time"
        );
        const cJSON *type = cJSON_GetObjectItemCaseSensitive(
            slot, "type"
        );
        const cJSON *max_size = cJSON_GetObjectItemCaseSensitive(
            slot, "max_size"
        );
        const cJSON *active = cJSON_GetObjectItemCaseSensitive(
            slot, "active_count"
        );

        printf("\nSlot ID: %lld\n",
               (long long)(cJSON_IsNumber(slot_id)
                               ? slot_id->valuedouble : 0));

        printf("Teacher: %s\n",
               cJSON_IsString(teacher) ? teacher->valuestring : "Unknown");

        if (cJSON_IsNumber(start) && cJSON_IsNumber(end)) {
            time_t start_time = (time_t)start->valuedouble;
            time_t end_time = (time_t)end->valuedouble;
            struct tm start_tm, end_tm;
            char start_text[32], end_text[32];

            if (localtime_r(&start_time, &start_tm) != NULL &&
                localtime_r(&end_time, &end_tm) != NULL) {
                strftime(start_text, sizeof(start_text),
                         "%Y-%m-%d %H:%M", &start_tm);
                strftime(end_text, sizeof(end_text),
                         "%Y-%m-%d %H:%M", &end_tm);

                printf("Time: %s - %s\n", start_text, end_text);
            }
        }

        printf("Type: %s\n",
               cJSON_IsString(type) ? type->valuestring : "Unknown");

        printf("Capacity: %d / %d\n",
               cJSON_IsNumber(active) ? active->valueint : 0,
               cJSON_IsNumber(max_size) ? max_size->valueint : 0);
    }

    cJSON_Delete(response);
}

static void student_book_slot(ClientConnection *connection) {
    int64_t slot_id;

    printf("\n========== BOOK SLOT ==========\n");

    if (!read_int64("Slot ID: ", &slot_id) || slot_id <= 0) {
        printf("Invalid slot ID.\n");
        return;
    }

    char choice[INPUT_LEN];

    printf("Booking mode:\n");
    printf("1. Individual\n");
    printf("2. Group\n");

    if (!read_input("Choose mode: ", choice, sizeof(choice))) {
        return;
    }

    const char *mode;

    if (strcmp(choice, "1") == 0) {
        mode = "individual";
    } else if (strcmp(choice, "2") == 0) {
        mode = "group";
    } else {
        printf("Invalid booking mode.\n");
        return;
    }

    cJSON *data = cJSON_CreateObject();

    if (data == NULL) {
        return;
    }

    cJSON_AddNumberToObject(data, "slot_id", (double)slot_id);
    cJSON_AddStringToObject(data, "mode", mode);

    cJSON *response = send_command(connection, "BOOK", data);

    if (response == NULL) {
        printf("No response from server.\n");
        return;
    }

    if (get_response_code(response) == PROTO_OK) {
        const cJSON *result = cJSON_GetObjectItemCaseSensitive(
            response, "data"
        );
        const cJSON *booking_id = cJSON_GetObjectItemCaseSensitive(
            result, "booking_id"
        );

        printf("Booking successful!\n");

        if (cJSON_IsNumber(booking_id)) {
            printf("Booking ID: %lld\n",
                   (long long)booking_id->valuedouble);
        }
    } else {
        print_response_error(response);
    }

    cJSON_Delete(response);
}

static void student_cancel_booking(ClientConnection *connection) {
    int64_t booking_id;

    printf("\n========== CANCEL BOOKING ==========\n");

    if (!read_int64("Booking ID: ", &booking_id) || booking_id <= 0) {
        printf("Invalid booking ID.\n");
        return;
    }

    cJSON *data = cJSON_CreateObject();
    if (data == NULL) {
        return;
    }

    cJSON_AddNumberToObject(data, "booking_id", (double)booking_id);

    cJSON *response = send_command(connection, "CANCEL", data);

    if (response == NULL) {
        printf("No response from server.\n");
        return;
    }

    if (get_response_code(response) == PROTO_OK) {
        printf("Booking cancelled successfully.\n");
    } else {
        print_response_error(response);
    }

    cJSON_Delete(response);
}

static void student_view_week(ClientConnection *connection) {
    char start_input[INPUT_LEN];
    char end_input[INPUT_LEN];
    time_t start_time, end_time;

    printf("\n========== VIEW WEEK ==========\n");
    printf("Enter dates in YYYY-MM-DD format.\n");

    if (!read_input("Start date: ", start_input, sizeof(start_input)) ||
        !read_input("End date: ", end_input, sizeof(end_input))) {
        return;
    }

    if (!parse_date(start_input, &start_time) ||
        !parse_date(end_input, &end_time)) {
        printf("Invalid date. Use YYYY-MM-DD.\n");
        return;
    }

    if (end_time < start_time) {
        printf("End date must not be before start date.\n");
        return;
    }

    /* VIEW_WEEK sử dụng khoảng [start_time, end_time). */
    end_time += 24 * 60 * 60;

    cJSON *data = cJSON_CreateObject();

    if (data == NULL) {
        return;
    }

    cJSON_AddNumberToObject(data, "start_time", (double)start_time);
    cJSON_AddNumberToObject(data, "end_time", (double)end_time);

    cJSON *response = send_command(connection, "VIEW_WEEK", data);

    if (response == NULL) {
        printf("No response from server.\n");
        return;
    }

    if (get_response_code(response) == PROTO_OK) {
        printf("\n========== YOUR BOOKINGS ==========\n");
        print_json_data(response);
    } else {
        print_response_error(response);
    }

    cJSON_Delete(response);
}


/* Parse local datetime: YYYY-MM-DD HH:MM */
static int parse_datetime(const char *input, time_t *timestamp) {
    int year, month, day, hour, minute;
    char extra;

    if (sscanf(input, "%d-%d-%d %d:%d%c",
               &year, &month, &day, &hour, &minute, &extra) != 5) {
        return 0;
    }

    if (year < 1970 || month < 1 || month > 12 ||
        day < 1 || day > 31 || hour < 0 || hour > 23 ||
        minute < 0 || minute > 59) {
        return 0;
    }

    struct tm value = {0};
    value.tm_year = year - 1900;
    value.tm_mon = month - 1;
    value.tm_mday = day;
    value.tm_hour = hour;
    value.tm_min = minute;
    value.tm_isdst = -1;

    time_t result = mktime(&value);
    if (result == (time_t)-1) {
        return 0;
    }

    struct tm check;
    if (localtime_r(&result, &check) == NULL ||
        check.tm_year != year - 1900 ||
        check.tm_mon != month - 1 ||
        check.tm_mday != day ||
        check.tm_hour != hour ||
        check.tm_min != minute) {
        return 0;
    }

    *timestamp = result;
    return 1;
}

static int read_slot_type(char *type, size_t size) {
    char choice[INPUT_LEN];

    printf("Slot type:\n");
    printf("1. Individual\n");
    printf("2. Group\n");
    printf("3. Both\n");

    if (!read_input("Choose type: ", choice, sizeof(choice))) {
        return 0;
    }

    const char *selected = NULL;

    if (strcmp(choice, "1") == 0) {
        selected = "individual";
    } else if (strcmp(choice, "2") == 0) {
        selected = "group";
    } else if (strcmp(choice, "3") == 0) {
        selected = "both";
    } else {
        printf("Invalid slot type.\n");
        return 0;
    }

    if (strlen(selected) + 1 > size) {
        return 0;
    }

    strcpy(type, selected);
    return 1;
}

static void teacher_create_slot(ClientConnection *connection) {
    char start_input[INPUT_LEN];
    char end_input[INPUT_LEN];
    char type[32];
    int64_t max_size;
    time_t start_time, end_time;

    printf("\n========== CREATE SLOT ==========\n");
    printf("Datetime format: YYYY-MM-DD HH:MM\n");

    if (!read_input("Start time: ", start_input, sizeof(start_input)) ||
        !read_input("End time: ", end_input, sizeof(end_input)) ||
        !read_int64("Maximum capacity: ", &max_size) ||
        !read_slot_type(type, sizeof(type))) {
        return;
    }

    if (!parse_datetime(start_input, &start_time) ||
        !parse_datetime(end_input, &end_time)) {
        printf("Invalid datetime.\n");
        return;
    }

    if (end_time <= start_time || max_size < 1 || max_size > 1000) {
        printf("Invalid time range or capacity.\n");
        return;
    }

    cJSON *data = cJSON_CreateObject();
    if (data == NULL) {
        return;
    }

    cJSON_AddNumberToObject(data, "start_time", (double)start_time);
    cJSON_AddNumberToObject(data, "end_time", (double)end_time);
    cJSON_AddNumberToObject(data, "max_size", (double)max_size);
    cJSON_AddStringToObject(data, "type", type);

    cJSON *response = send_command(connection, "CREATE_SLOT", data);

    if (response == NULL) {
        printf("No response from server.\n");
        return;
    }

    if (get_response_code(response) == PROTO_OK) {
        const cJSON *result = cJSON_GetObjectItemCaseSensitive(
            response, "data"
        );
        const cJSON *slot_id = cJSON_GetObjectItemCaseSensitive(
            result, "slot_id"
        );

        printf("Slot created successfully.\n");
        if (cJSON_IsNumber(slot_id)) {
            printf("Slot ID: %lld\n", (long long)slot_id->valuedouble);
        }
    } else {
        print_response_error(response);
    }

    cJSON_Delete(response);
}

static void teacher_edit_slot(ClientConnection *connection) {
    int64_t slot_id, max_size;
    char start_input[INPUT_LEN];
    char end_input[INPUT_LEN];
    char type[32];
    time_t start_time, end_time;

    printf("\n========== EDIT SLOT ==========\n");

    if (!read_int64("Slot ID: ", &slot_id) || slot_id <= 0) {
        printf("Invalid slot ID.\n");
        return;
    }

    printf("Datetime format: YYYY-MM-DD HH:MM\n");

    if (!read_input("New start time: ", start_input, sizeof(start_input)) ||
        !read_input("New end time: ", end_input, sizeof(end_input)) ||
        !read_int64("New maximum capacity: ", &max_size) ||
        !read_slot_type(type, sizeof(type))) {
        return;
    }

    if (!parse_datetime(start_input, &start_time) ||
        !parse_datetime(end_input, &end_time)) {
        printf("Invalid datetime.\n");
        return;
    }

    if (end_time <= start_time || max_size < 1 || max_size > 1000) {
        printf("Invalid time range or capacity.\n");
        return;
    }

    cJSON *data = cJSON_CreateObject();
    if (data == NULL) {
        return;
    }

    cJSON_AddNumberToObject(data, "slot_id", (double)slot_id);
    cJSON_AddNumberToObject(data, "start_time", (double)start_time);
    cJSON_AddNumberToObject(data, "end_time", (double)end_time);
    cJSON_AddNumberToObject(data, "max_size", (double)max_size);
    cJSON_AddStringToObject(data, "type", type);

    cJSON *response = send_command(connection, "EDIT_SLOT", data);

    if (response == NULL) {
        printf("No response from server.\n");
        return;
    }

    if (get_response_code(response) == PROTO_OK) {
        printf("Slot updated successfully.\n");
    } else {
        print_response_error(response);
    }

    cJSON_Delete(response);
}

static void teacher_view_day(ClientConnection *connection) {
    char date_input[INPUT_LEN];
    time_t start_time;

    printf("\n========== VIEW DAY ==========\n");
    printf("Date format: YYYY-MM-DD\n");

    if (!read_input("Date: ", date_input, sizeof(date_input))) {
        return;
    }

    if (!parse_date(date_input, &start_time)) {
        printf("Invalid date.\n");
        return;
    }

    struct tm next_day;
    if (localtime_r(&start_time, &next_day) == NULL) {
        printf("Cannot process date.\n");
        return;
    }

    next_day.tm_mday += 1;
    next_day.tm_isdst = -1;

    time_t end_time = mktime(&next_day);
    if (end_time == (time_t)-1) {
        printf("Cannot calculate end of day.\n");
        return;
    }

    cJSON *data = cJSON_CreateObject();
    if (data == NULL) {
        return;
    }

    cJSON_AddNumberToObject(data, "start_time", (double)start_time);
    cJSON_AddNumberToObject(data, "end_time", (double)end_time);

    cJSON *response = send_command(connection, "VIEW_DAY", data);

    if (response == NULL) {
        printf("No response from server.\n");
        return;
    }

    if (get_response_code(response) == PROTO_OK) {
        printf("\n========== DAILY SCHEDULE ==========\n");
        print_json_data(response);
    } else {
        print_response_error(response);
    }

    cJSON_Delete(response);
}

static void teacher_add_minutes(ClientConnection *connection) {
    int64_t booking_id;
    char content[INPUT_LEN];

    printf("\n========== ADD MEETING MINUTES ==========\n");

    if (!read_int64("Booking ID: ", &booking_id) || booking_id <= 0) {
        printf("Invalid booking ID.\n");
        return;
    }

    if (!read_input("Meeting minutes: ", content, sizeof(content))) {
        return;
    }

    if (content[0] == '\0') {
        printf("Meeting minutes cannot be empty.\n");
        return;
    }

    cJSON *data = cJSON_CreateObject();
    if (data == NULL) {
        return;
    }

    cJSON_AddNumberToObject(data, "booking_id", (double)booking_id);
    cJSON_AddStringToObject(data, "content", content);

    cJSON *response = send_command(connection, "ADD_MINUTES", data);

    if (response == NULL) {
        printf("No response from server.\n");
        return;
    }

    if (get_response_code(response) == PROTO_OK) {
        printf("Meeting minutes saved successfully.\n");
    } else {
        print_response_error(response);
    }

    cJSON_Delete(response);
}

static void teacher_view_history(ClientConnection *connection) {
    printf("\n========== BOOKING HISTORY ==========\n");

    cJSON *response = send_command(
        connection, "HISTORY", cJSON_CreateObject()
    );

    if (response == NULL) {
        printf("No response from server.\n");
        return;
    }

    if (get_response_code(response) == PROTO_OK) {
        print_json_data(response);
    } else {
        print_response_error(response);
    }

    cJSON_Delete(response);
}



static void show_role_menu(
    ClientConnection *connection,
    const char *role
) {
    char choice[INPUT_LEN];

    if (strcmp(role, "student") == 0) {
        while (1) {
            printf("\n====================================\n");
            printf("           STUDENT MENU\n");
            printf("====================================\n");
            printf("1. View available slots\n");
            printf("2. Book a slot\n");
            printf("3. Cancel booking\n");
            printf("4. View weekly schedule\n");
            printf("0. Logout\n");

            if (!read_input("Choose: ", choice, sizeof(choice))) {
                return;
            }

            if (strcmp(choice, "1") == 0) {
                student_list_slots(connection);
            } else if (strcmp(choice, "2") == 0) {
                student_book_slot(connection);
            } else if (strcmp(choice, "3") == 0) {
                student_cancel_booking(connection);
            } else if (strcmp(choice, "4") == 0) {
                student_view_week(connection);
            } else if (strcmp(choice, "0") == 0) {
                if (logout_account(connection)) {
                    return;
                }
            } else {
                printf("Invalid selection.\n");
            }
        }
    } else if (strcmp(role, "teacher") == 0) {
        while (1) {
            printf("\n====================================\n");
            printf("           TEACHER MENU\n");
            printf("====================================\n");
            printf("1. View my slots\n");
            printf("2. Create a slot\n");
            printf("3. Edit a slot\n");
            printf("4. View daily schedule\n");
            printf("5. Add meeting minutes\n");
            printf("6. View booking history\n");
            printf("0. Logout\n");

            if (!read_input("Choose: ", choice, sizeof(choice))) {
                return;
            }

            if (strcmp(choice, "1") == 0) {
                student_list_slots(connection);
            } else if (strcmp(choice, "2") == 0) {
                teacher_create_slot(connection);
            } else if (strcmp(choice, "3") == 0) {
                teacher_edit_slot(connection);
            } else if (strcmp(choice, "4") == 0) {
                teacher_view_day(connection);
            } else if (strcmp(choice, "5") == 0) {
                teacher_add_minutes(connection);
            } else if (strcmp(choice, "6") == 0) {
                teacher_view_history(connection);
            } else if (strcmp(choice, "0") == 0) {
                if (logout_account(connection)) {
                    return;
                }
            } else {
                printf("Invalid selection.\n");
            }
        }
    } else {
        printf("Unknown account role: %s\n", role);
        logout_account(connection);
    }
}

int main(int argc, char *argv[]) {
    const char *host = "127.0.0.1";
    const char *port = "5000";

    if (argc >= 2) {
        host = argv[1];
    }

    if (argc >= 3) {
        port = argv[2];
    }

    ClientConnection connection = {
        .fd = -1,
        .reader = NULL,
        .connected = 0
    };

    printf("====================================\n");
    printf("       MEETING SCHEDULER CLIENT\n");
    printf("====================================\n");
    printf("Connecting to %s:%s ...\n", host, port);

    if (client_connect(&connection, host, port) != 0) {
        fprintf(stderr, "Connection failed.\n");
        return EXIT_FAILURE;
    }

    printf("Connected successfully!\n");

    char choice[INPUT_LEN];

    while (connection.connected) {
        printf("\n====================================\n");
        printf("              MAIN MENU\n");
        printf("====================================\n");
        printf("1. Login\n");
        printf("2. Register\n");
        printf("0. Exit\n");

        if (!read_input("Choose: ", choice, sizeof(choice))) {
            break;
        }

        if (strcmp(choice, "1") == 0) {
            char role[INPUT_LEN];

            if (login_account(&connection, role, sizeof(role))) {
                show_role_menu(&connection, role);
            }
        } else if (strcmp(choice, "2") == 0) {
            register_account(&connection);
        } else if (strcmp(choice, "0") == 0) {
            break;
        } else {
            printf("Invalid selection.\n");
        }
    }

    client_disconnect(&connection);
    printf("Disconnected from server. Goodbye!\n");

    return EXIT_SUCCESS;
}
