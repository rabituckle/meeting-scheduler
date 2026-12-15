
#ifndef MODELS_H
#define MODELS_H

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

/* Giới hạn theo nghiệp vụ */
#define USERNAME_MIN       3
#define USERNAME_MAX       32
#define PASSWORD_MIN       6
#define PASSWORD_MAX       64
#define DISPLAY_NAME_MAX   100
#define MINUTES_MAX        2000

/* Kích thước buffer, bao gồm ký tự kết thúc '\0' */
#define USERNAME_LEN       (USERNAME_MAX + 1)
#define PASSWORD_LEN       (PASSWORD_MAX + 1)
#define PASSWORD_STORAGE_LEN 128
#define DISPLAY_NAME_LEN  (DISPLAY_NAME_MAX + 1)
#define MINUTES_LEN        (MINUTES_MAX + 1)

/* Mã lỗi nghiệp vụ */
#define ERR_SUCCESS             0
#define ERR_USER_EXISTS        -1
#define ERR_FULL               -2
#define ERR_INVALID_AUTH       -3

#define ERR_SLOT_OVERLAP       -4
#define ERR_INVALID_TIME       -5
#define ERR_SLOT_NOT_FOUND     -6
#define ERR_SLOT_BOOKED        -7

#define ERR_SLOT_FULL          -8
#define ERR_ALREADY_BOOKED     -9
#define ERR_STUDENT_OVERLAP   -10
#define ERR_CANNOT_CANCEL     -11
#define ERR_BOOKING_NOT_FOUND -12

#define ERR_MEETING_NOT_STARTED -13
#define ERR_STUDENT_NOT_IN_SLOT -14

#define ERR_FORBIDDEN          -15
#define ERR_MODE_NOT_ALLOWED   -16
#define ERR_TIME_IN_PAST       -17
#define ERR_INVALID_FIELD      -18
#define ERR_USER_NOT_FOUND     -19
#define ERR_INTERNAL           -20

/* ID tương thích PostgreSQL BIGINT */
typedef int64_t UserId;
typedef int64_t SlotId;
typedef int64_t BookingId;

/* Vai trò tài khoản */
typedef enum {
    ROLE_STUDENT = 0,
    ROLE_TEACHER = 1
} Role;

/* Loại slot do giảng viên tạo */
typedef enum {
    SLOT_INDIVIDUAL = 0,
    SLOT_GROUP,
    SLOT_BOTH
} SlotType;

/* Chế độ của một booking */
typedef enum {
    BOOKING_INDIVIDUAL = 0,
    BOOKING_GROUP
} BookingMode;

/* Trạng thái booking */
typedef enum {
    BOOKING_ACTIVE = 0,
    BOOKING_CANCELLED
} BookingStatus;

/* Tài khoản */
typedef struct {
    UserId id;
    char username[USERNAME_LEN];
    char password[PASSWORD_STORAGE_LEN];
    char name[DISPLAY_NAME_LEN];
    Role role;
} User;

/* Slot của giảng viên */
typedef struct {
    SlotId id;
    UserId teacher_id;
    time_t start_time;
    time_t end_time;
    SlotType type;
    int max_size;
} Slot;

/* Lịch đặt của sinh viên */
typedef struct {
    BookingId id;
    SlotId slot_id;
    UserId student_id;
    BookingMode mode;
    BookingStatus status;
    time_t created_at;
    time_t cancelled_at;
    bool has_cancelled_slot_time;
    time_t cancelled_slot_start;
    time_t cancelled_slot_end;
} Booking;

/* Biên bản: mỗi booking có tối đa một biên bản */
typedef struct {
    BookingId booking_id;
    char content[MINUTES_LEN];
    time_t updated_at;
} Minutes;

#endif
