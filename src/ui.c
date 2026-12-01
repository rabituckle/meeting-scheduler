#include "ui.h"
#include "services.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <time.h>

/* ======================== INPUT HELPERS ======================== */

static void read_line(const char *prompt, char *buf, size_t size) {
    printf("%s", prompt);

    if (fgets(buf, (int)size, stdin) == NULL) {
        buf[0] = '\0';
        return;
    }

    buf[strcspn(buf, "\n")] = '\0';
}

static int read_int(const char *prompt, int *value) {
    char buf[64];
    char *end;

    read_line(prompt, buf, sizeof(buf));

    long result = strtol(buf, &end, 10);

    if (end == buf || *end != '\0') {
        return 0;
    }

    *value = (int)result;
    return 1;
}

static int read_id(const char *prompt, int64_t *value) {
    char buf[64];
    char *end;

    read_line(prompt, buf, sizeof(buf));

    long long result = strtoll(buf, &end, 10);

    if (end == buf || *end != '\0' || result <= 0) {
        return 0;
    }

    *value = (int64_t)result;
    return 1;
}

static int read_datetime(const char *prompt, time_t *result) {
    char buf[32];

    read_line(prompt, buf, sizeof(buf));

    *result = string_to_time_t(buf);
    return *result != (time_t)-1;
}

static int read_date(time_t *result) {
    char date[16];
    char datetime[32];

    read_line("Nhập ngày (YYYY-MM-DD): ", date, sizeof(date));

    snprintf(datetime, sizeof(datetime), "%s 00:00", date);

    *result = string_to_time_t(datetime);
    return *result != (time_t)-1;
}

static int read_slot_type(SlotType *type, int *capacity) {
    int choice;

    printf("\nLoại slot:\n");
    printf("[1] Individual - Cá nhân\n");
    printf("[2] Group      - Nhóm\n");
    printf("[3] Both       - Cá nhân hoặc nhóm\n");

    if (!read_int("Chọn loại: ", &choice)) {
        return 0;
    }

    if (choice == 1) {
        *type = SLOT_INDIVIDUAL;
        *capacity = 1;
        return 1;
    }

    if (choice == 2 || choice == 3) {
        *type = (choice == 2) ? SLOT_GROUP : SLOT_BOTH;

        if (!read_int("Sức chứa (2-50): ", capacity)) {
            return 0;
        }

        return *capacity >= 2 && *capacity <= 50;
    }

    return 0;
}

static void print_error(int result) {
    switch (result) {
        case ERR_USER_EXISTS:
            printf("-> Tên đăng nhập đã tồn tại.\n");
            break;

        case ERR_INVALID_AUTH:
            printf("-> Tên đăng nhập hoặc mật khẩu không chính xác.\n");
            break;

        case ERR_INVALID_FIELD:
            printf("-> Dữ liệu nhập không hợp lệ.\n");
            break;

        case ERR_INVALID_TIME:
            printf("-> Thời gian không hợp lệ.\n");
            break;

        case ERR_TIME_IN_PAST:
            printf("-> Thời gian bắt đầu đã qua.\n");
            break;

        case ERR_SLOT_NOT_FOUND:
            printf("-> Không tìm thấy slot.\n");
            break;

        case ERR_SLOT_OVERLAP:
            printf("-> Slot bị trùng thời gian với slot khác.\n");
            break;

        case ERR_SLOT_BOOKED:
            printf("-> Slot đã có người đặt, không thể sửa.\n");
            break;

        case ERR_SLOT_FULL:
            printf("-> Slot đã hết chỗ.\n");
            break;

        case ERR_ALREADY_BOOKED:
            printf("-> Bạn đã đặt slot này.\n");
            break;

        case ERR_STUDENT_OVERLAP:
            printf("-> Bạn đã có lịch hẹn khác bị trùng giờ.\n");
            break;

        case ERR_MODE_NOT_ALLOWED:
            printf("-> Hình thức đặt lịch không được phép hoặc đã bị khóa.\n");
            break;

        case ERR_CANNOT_CANCEL:
            printf("-> Không thể hủy lịch này.\n");
            break;

        case ERR_BOOKING_NOT_FOUND:
            printf("-> Không tìm thấy booking hợp lệ.\n");
            break;

        case ERR_MEETING_NOT_STARTED:
            printf("-> Cuộc hẹn chưa bắt đầu.\n");
            break;

        case ERR_FORBIDDEN:
            printf("-> Bạn không có quyền thực hiện thao tác này.\n");
            break;

        case ERR_FULL:
            printf("-> Bộ nhớ đã đầy.\n");
            break;

        default:
            printf("-> Có lỗi xảy ra (mã lỗi: %d).\n", result);
            break;
    }
}

static const char *slot_type_name(SlotType type) {
    switch (type) {
        case SLOT_INDIVIDUAL: return "Individual";
        case SLOT_GROUP: return "Group";
        case SLOT_BOTH: return "Both";
        default: return "Unknown";
    }
}

static const char *booking_mode_name(BookingMode mode) {
    return mode == BOOKING_INDIVIDUAL ? "Individual" : "Group";
}

static int read_booking_mode(BookingMode *mode) {
    int choice;

    printf("\nHình thức đặt lịch:\n");
    printf("[1] Individual - Cá nhân\n");
    printf("[2] Group      - Nhóm\n");

    if (!read_int("Chọn hình thức: ", &choice)) {
        return 0;
    }

    if (choice == 1) {
        *mode = BOOKING_INDIVIDUAL;
        return 1;
    }

    if (choice == 2) {
        *mode = BOOKING_GROUP;
        return 1;
    }

    return 0;
}

/* ======================== REGISTER / LOGIN ======================== */

void handle_register(void) {
    char username[USERNAME_LEN];
    char password[PASSWORD_LEN];
    char name[DISPLAY_NAME_LEN];

    int role_choice;
    UserId new_user_id;

    printf("\n========== ĐĂNG KÝ TÀI KHOẢN ==========\n");

    read_line("Tên đăng nhập: ", username, sizeof(username));
    read_line("Mật khẩu: ", password, sizeof(password));
    read_line("Họ và tên: ", name, sizeof(name));

    printf("\nVai trò:\n");
    printf("[0] Sinh viên\n");
    printf("[1] Giảng viên\n");

    if (!read_int("Chọn vai trò: ", &role_choice) ||
        (role_choice != 0 && role_choice != 1)) {
        printf("-> Vai trò không hợp lệ.\n");
        return;
    }

    Role role = role_choice == 0 ? ROLE_STUDENT : ROLE_TEACHER;

    int result = register_user(
        username,
        password,
        name,
        role,
        &new_user_id
    );

    if (result == ERR_SUCCESS) {
        printf("-> Đăng ký thành công! User ID: %" PRId64 "\n",
               new_user_id);
    } else {
        print_error(result);
    }
}

User *handle_login(void) {
    static User logged_in;

    char username[USERNAME_LEN];
    char password[PASSWORD_LEN];

    printf("\n========== ĐĂNG NHẬP ==========\n");

    read_line("Tên đăng nhập: ", username, sizeof(username));
    read_line("Mật khẩu: ", password, sizeof(password));

    int result = login_user(username, password, &logged_in);

    if (result != ERR_SUCCESS) {
        print_error(result);
        return NULL;
    }

    printf("-> Đăng nhập thành công!\n");
    return &logged_in;
}

/* ======================== AVAILABLE SLOTS ======================== */

bool handle_view_available_slots(void) {
    AvailableSlotView views[SERVICE_MAX_SLOTS];
    size_t count = 0;

    printf("\n========== DANH SÁCH SLOT CÒN CHỖ ==========\n");

    int result = service_get_available_slots(
        time(NULL),
        views,
        SERVICE_MAX_SLOTS,
        &count
    );

    if (result != ERR_SUCCESS) {
        print_error(result);
        return false;
    }

    if (count == 0) {
        printf("Hiện không có slot nào còn chỗ.\n");
        return false;
    }

    for (size_t i = 0; i < count; i++) {
        char start[32], end[32];

        time_t_to_string(
            views[i].slot.start_time,
            start,
            sizeof(start)
        );

        time_t_to_string(
            views[i].slot.end_time,
            end,
            sizeof(end)
        );

        printf(
            "\nSlot #%" PRId64
            "\n  Giảng viên: %s"
            "\n  Thời gian: %s -> %s"
            "\n  Loại: %s"
            "\n  Sức chứa: %d/%d",
            views[i].slot.id,
            views[i].teacher_name,
            start,
            end,
            slot_type_name(views[i].slot.type),
            views[i].active_count,
            views[i].slot.max_size
        );

        if (views[i].mode_locked) {
            printf(
                "\n  Hình thức đã khóa: %s",
                booking_mode_name(views[i].locked_mode)
            );
        }

        printf("\n");
    }

    return true;
}

/* ======================== BOOK SLOT ======================== */

void handle_book_slot(User *student) {
    if (!handle_view_available_slots()) {
        return;
    }

    int64_t slot_id;
    BookingId booking_id;
    BookingMode mode;

    if (!read_id("\nNhập Slot ID muốn đặt: ", &slot_id)) {
        printf("-> Slot ID không hợp lệ.\n");
        return;
    }

    if (!read_booking_mode(&mode)) {
        printf("-> Hình thức đặt lịch không hợp lệ.\n");
        return;
    }

    int result = book_slot(
        student->id,
        slot_id,
        mode,
        time(NULL),
        &booking_id
    );

    if (result == ERR_SUCCESS) {
        printf("-> Đặt lịch thành công! Booking ID: %" PRId64 "\n",
               booking_id);
    } else {
        print_error(result);
    }
}

/* ======================== CANCEL BOOKING ======================== */

void handle_cancel_booking(User *student) {
    StudentBookingView views[SERVICE_MAX_BOOKINGS];
    size_t count = 0;

    printf("\n========== LỊCH ĐÃ ĐẶT ==========\n");

    int result = service_get_student_bookings(
        student->id,
        views,
        SERVICE_MAX_BOOKINGS,
        &count
    );

    if (result != ERR_SUCCESS) {
        print_error(result);
        return;
    }

    if (count == 0) {
        printf("Bạn chưa có lịch đặt nào.\n");
        return;
    }

    for (size_t i = 0; i < count; i++) {
        char start[32], end[32];

        time_t_to_string(
            views[i].slot.start_time,
            start,
            sizeof(start)
        );

        time_t_to_string(
            views[i].slot.end_time,
            end,
            sizeof(end)
        );

        printf(
            "\nBooking #%" PRId64
            " | Slot #%" PRId64
            "\n  Giảng viên: %s"
            "\n  Thời gian: %s -> %s"
            "\n  Hình thức: %s\n",
            views[i].booking.id,
            views[i].slot.id,
            views[i].teacher_name,
            start,
            end,
            booking_mode_name(views[i].booking.mode)
        );
    }

    int64_t booking_id;

    if (!read_id("\nNhập Booking ID muốn hủy: ", &booking_id)) {
        printf("-> Booking ID không hợp lệ.\n");
        return;
    }

    result = cancel_booking(
        student->id,
        booking_id,
        time(NULL)
    );

    if (result == ERR_SUCCESS) {
        printf("-> Hủy lịch thành công!\n");
    } else {
        print_error(result);
    }
}

/* ======================== STUDENT WEEKLY SCHEDULE ======================== */

void handle_view_weekly_schedule(User *student) {
    time_t target;

    printf("\n========== LỊCH THEO TUẦN ==========\n");

    if (!read_date(&target)) {
        printf("-> Ngày không hợp lệ.\n");
        return;
    }

    time_t week_start = get_monday_of_week(target);
    time_t week_end = add_calendar_days(week_start, 7);

    StudentBookingView views[SERVICE_MAX_BOOKINGS];
    size_t count = 0;

    int result = service_get_student_schedule(
        student->id,
        week_start,
        week_end,
        views,
        SERVICE_MAX_BOOKINGS,
        &count
    );

    if (result != ERR_SUCCESS) {
        print_error(result);
        return;
    }

    char start_str[32], end_str[32];

    time_t_to_string(week_start, start_str, sizeof(start_str));
    time_t_to_string(week_end, end_str, sizeof(end_str));

    printf("Tuần: %s đến trước %s\n", start_str, end_str);

    if (count == 0) {
        printf("Không có lịch hẹn trong tuần này.\n");
        return;
    }

    for (size_t i = 0; i < count; i++) {
        char start[32], end[32];

        time_t_to_string(
            views[i].slot.start_time,
            start,
            sizeof(start)
        );

        time_t_to_string(
            views[i].slot.end_time,
            end,
            sizeof(end)
        );

        printf(
            "\nBooking #%" PRId64
            " | Giảng viên: %s"
            "\n  %s -> %s"
            "\n  Hình thức: %s\n",
            views[i].booking.id,
            views[i].teacher_name,
            start,
            end,
            booking_mode_name(views[i].booking.mode)
        );
    }
}

/* ======================== TEACHER ADD SLOT ======================== */

void handle_add_slot(User *lecturer) {
    time_t start, end;
    SlotType type;
    int capacity;
    SlotId new_slot_id;

    printf("\n========== KHAI BÁO SLOT ==========\n");

    if (!read_datetime("Thời gian bắt đầu (YYYY-MM-DD HH:MM): ", &start) ||
        !read_datetime("Thời gian kết thúc (YYYY-MM-DD HH:MM): ", &end)) {
        printf("-> Định dạng thời gian không hợp lệ.\n");
        return;
    }

    if (!read_slot_type(&type, &capacity)) {
        printf("-> Loại slot hoặc sức chứa không hợp lệ.\n");
        return;
    }

    int result = add_slot(
        lecturer->id,
        start,
        end,
        type,
        capacity,
        time(NULL),
        &new_slot_id
    );

    if (result == ERR_SUCCESS) {
        printf("-> Tạo slot thành công! Slot ID: %" PRId64 "\n",
               new_slot_id);
    } else {
        print_error(result);
    }
}

/* ======================== TEACHER UPDATE SLOT ======================== */

void handle_update_slot(User *lecturer) {
    int64_t slot_id;
    time_t start, end;
    SlotType type;
    int capacity;

    printf("\n========== SỬA SLOT ==========\n");

    if (!read_id("Nhập Slot ID: ", &slot_id)) {
        printf("-> Slot ID không hợp lệ.\n");
        return;
    }

    if (!read_datetime("Thời gian bắt đầu mới: ", &start) ||
        !read_datetime("Thời gian kết thúc mới: ", &end)) {
        printf("-> Định dạng thời gian không hợp lệ.\n");
        return;
    }

    if (!read_slot_type(&type, &capacity)) {
        printf("-> Loại slot hoặc sức chứa không hợp lệ.\n");
        return;
    }

    int result = update_slot(
        lecturer->id,
        slot_id,
        start,
        end,
        type,
        capacity,
        time(NULL)
    );

    if (result == ERR_SUCCESS) {
        printf("-> Cập nhật slot thành công!\n");
    } else {
        print_error(result);
    }
}

/* ======================== TEACHER DAILY SCHEDULE ======================== */

void handle_view_daily_schedule(User *lecturer) {
    time_t day_start;

    printf("\n========== LỊCH THEO NGÀY ==========\n");

    if (!read_date(&day_start)) {
        printf("-> Ngày không hợp lệ.\n");
        return;
    }

    time_t day_end = add_calendar_days(day_start, 1);

    TeacherSlotView views[SERVICE_MAX_SLOTS];
    size_t count = 0;

    int result = service_get_teacher_schedule(
        lecturer->id,
        day_start,
        day_end,
        views,
        SERVICE_MAX_SLOTS,
        &count
    );

    if (result != ERR_SUCCESS) {
        print_error(result);
        return;
    }

    if (count == 0) {
        printf("Không có slot nào trong ngày này.\n");
        return;
    }

    for (size_t i = 0; i < count; i++) {
        char start[32], end[32];

        time_t_to_string(
            views[i].slot.start_time,
            start,
            sizeof(start)
        );

        time_t_to_string(
            views[i].slot.end_time,
            end,
            sizeof(end)
        );

        printf(
            "\nSlot #%" PRId64
            "\n  %s -> %s"
            "\n  Loại: %s"
            "\n  Đã đặt: %d/%d\n",
            views[i].slot.id,
            start,
            end,
            slot_type_name(views[i].slot.type),
            views[i].active_count,
            views[i].slot.max_size
        );

        SlotBookingView bookings[SERVICE_MAX_BOOKINGS];
        size_t booking_count = 0;

        result = service_get_slot_bookings(
            lecturer->id,
            views[i].slot.id,
            bookings,
            SERVICE_MAX_BOOKINGS,
            &booking_count
        );

        if (result != ERR_SUCCESS) {
            print_error(result);
            continue;
        }

        if (booking_count == 0) {
            printf("  (Chưa có sinh viên đặt)\n");
            continue;
        }

        for (size_t j = 0; j < booking_count; j++) {
            printf(
                "  + %s | Student ID: %" PRId64
                " | Booking ID: %" PRId64 "\n",
                bookings[j].student.name,
                bookings[j].booking.student_id,
                bookings[j].booking.id
            );
        }
    }
}

/* ======================== TEACHER ADD MINUTES ======================== */

void handle_add_minutes(User *lecturer) {
    int64_t slot_id;
    char content[MINUTES_LEN];

    printf("\n========== GHI BIÊN BẢN CUỘC HỌP ==========\n");

    if (!read_id("Nhập Slot ID: ", &slot_id)) {
        printf("-> Slot ID không hợp lệ.\n");
        return;
    }

    SlotBookingView bookings[SERVICE_MAX_BOOKINGS];
    size_t count = 0;

    int result = service_get_slot_bookings(
        lecturer->id,
        slot_id,
        bookings,
        SERVICE_MAX_BOOKINGS,
        &count
    );

    if (result != ERR_SUCCESS) {
        print_error(result);
        return;
    }

    if (count == 0) {
        printf("Slot chưa có sinh viên đặt.\n");
        return;
    }

    printf("\nDanh sách booking:\n");

    for (size_t i = 0; i < count; i++) {
        printf(
            "[Booking #%" PRId64 "] %s | Student ID: %" PRId64 "\n",
            bookings[i].booking.id,
            bookings[i].student.name,
            bookings[i].booking.student_id
        );
    }

    int64_t booking_id;

    if (!read_id("\nNhập Booking ID cần ghi biên bản: ", &booking_id)) {
        printf("-> Booking ID không hợp lệ.\n");
        return;
    }

    read_line(
        "Nội dung biên bản (tối đa 2000 bytes): ",
        content,
        sizeof(content)
    );

    result = add_minutes(
        lecturer->id,
        booking_id,
        content,
        time(NULL)
    );

    if (result == ERR_SUCCESS) {
        printf("-> Lưu biên bản thành công!\n");
    } else {
        print_error(result);
    }
}

/* ======================== TEACHER HISTORY ======================== */

void handle_view_student_history(User *lecturer) {
    int64_t student_id;

    printf("\n========== LỊCH SỬ GẶP SINH VIÊN ==========\n");

    if (!read_id("Nhập Student ID: ", &student_id)) {
        printf("-> Student ID không hợp lệ.\n");
        return;
    }

    TeacherHistoryView views[SERVICE_MAX_BOOKINGS];
    size_t count = 0;

    int result = service_get_teacher_history(
        lecturer->id,
        time(NULL),
        views,
        SERVICE_MAX_BOOKINGS,
        &count
    );

    if (result != ERR_SUCCESS) {
        print_error(result);
        return;
    }

    bool found = false;

    printf("\nLịch sử với sinh viên ID: %" PRId64 "\n", student_id);

    for (size_t i = 0; i < count; i++) {
        if (views[i].booking.student_id != student_id) {
            continue;
        }

        char start[32], end[32];

        time_t_to_string(
            views[i].slot.start_time,
            start,
            sizeof(start)
        );

        time_t_to_string(
            views[i].slot.end_time,
            end,
            sizeof(end)
        );

        printf(
            "\nSlot #%" PRId64
            " | Booking #%" PRId64
            "\n  Sinh viên: %s"
            "\n  Thời gian: %s -> %s\n",
            views[i].slot.id,
            views[i].booking.id,
            views[i].student.name,
            start,
            end
        );

        if (views[i].has_minutes) {
            printf("  Biên bản: %s\n", views[i].minutes.content);
        } else {
            printf("  Biên bản: (Chưa có)\n");
        }

        found = true;
    }

    if (!found) {
        printf("Không tìm thấy lịch sử phù hợp.\n");
    }
}

/* ======================== STUDENT MENU ======================== */

void menu_student(User *user) {
    int choice;

    while (1) {
        printf("\n========== SINH VIÊN: %s ==========\n", user->name);
        printf("[1] Xem slot còn chỗ\n");
        printf("[2] Đặt lịch hẹn\n");
        printf("[3] Hủy lịch hẹn\n");
        printf("[4] Xem lịch theo tuần\n");
        printf("[0] Đăng xuất\n");

        if (!read_int("Chọn chức năng: ", &choice)) {
            printf("-> Vui lòng nhập số hợp lệ.\n");
            continue;
        }

        switch (choice) {
            case 1:
                handle_view_available_slots();
                break;

            case 2:
                handle_book_slot(user);
                break;

            case 3:
                handle_cancel_booking(user);
                break;

            case 4:
                handle_view_weekly_schedule(user);
                break;

            case 0:
                return;

            default:
                printf("-> Chức năng không hợp lệ.\n");
        }
    }
}

/* ======================== TEACHER MENU ======================== */

void menu_lecturer(User *user) {
    int choice;

    while (1) {
        printf("\n========== GIẢNG VIÊN: %s ==========\n", user->name);
        printf("[1] Khai báo slot rảnh\n");
        printf("[2] Sửa slot rảnh\n");
        printf("[3] Xem lịch theo ngày\n");
        printf("[4] Nhập biên bản\n");
        printf("[5] Xem lịch sử gặp sinh viên\n");
        printf("[0] Đăng xuất\n");

        if (!read_int("Chọn chức năng: ", &choice)) {
            printf("-> Vui lòng nhập số hợp lệ.\n");
            continue;
        }

        switch (choice) {
            case 1:
                handle_add_slot(user);
                break;

            case 2:
                handle_update_slot(user);
                break;

            case 3:
                handle_view_daily_schedule(user);
                break;

            case 4:
                handle_add_minutes(user);
                break;

            case 5:
                handle_view_student_history(user);
                break;

            case 0:
                return;

            default:
                printf("-> Chức năng không hợp lệ.\n");
        }
    }
}