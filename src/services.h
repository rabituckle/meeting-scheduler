
#ifndef SERVICES_H
#define SERVICES_H

#include "models.h"

#include <stddef.h>
#include <stdbool.h>

#define SERVICE_MAX_SLOTS 200
#define SERVICE_MAX_BOOKINGS 500

/* Dữ liệu tổng hợp dành cho UI. */

typedef struct {
    Slot slot;
    char teacher_name[DISPLAY_NAME_LEN];
    int active_count;
    bool mode_locked;
    BookingMode locked_mode;
} AvailableSlotView;

typedef struct {
    Booking booking;
    Slot slot;
    char teacher_name[DISPLAY_NAME_LEN];
} StudentBookingView;

typedef struct {
    Slot slot;
    int active_count;
} TeacherSlotView;

typedef struct {
    Booking booking;
    User student;
    bool has_minutes;
    Minutes minutes;
} SlotBookingView;

typedef struct {
    Booking booking;
    Slot slot;
    User student;
    bool has_minutes;
    Minutes minutes;
} TeacherHistoryView;

typedef struct {
    Booking booking;
    char student_name[DISPLAY_NAME_LEN];
} CancellationView;

/* Lifecycle */
int services_init(void);
void services_shutdown(void);

/* Authentication */
bool service_is_username_exists(const char *username);

int register_user(
    const char *username,
    const char *password,
    const char *name,
    Role role,
    UserId *out_user_id
);

int login_user(
    const char *username,
    const char *password,
    User *out_user
);

/* Slot management */
int add_slot(
    UserId teacher_id,
    time_t start,
    time_t end,
    SlotType type,
    int max_size,
    time_t now,
    SlotId *out_slot_id
);

int update_slot(
    UserId teacher_id,
    SlotId slot_id,
    time_t new_start,
    time_t new_end,
    SlotType new_type,
    int new_max_size,
    time_t now
);

/* Booking management */
int book_slot(
    UserId student_id,
    SlotId slot_id,
    BookingMode mode,
    time_t now,
    BookingId *out_booking_id
);

int cancel_booking(
    UserId student_id,
    BookingId booking_id,
    time_t now
);

/* Minutes */
int add_minutes(
    UserId teacher_id,
    BookingId booking_id,
    const char *content,
    time_t now
);

/* Queries */
int service_get_available_slots(
    time_t now,
    AvailableSlotView *out,
    size_t capacity,
    size_t *out_count
);

int service_get_student_bookings(
    UserId student_id,
    StudentBookingView *out,
    size_t capacity,
    size_t *out_count
);

int service_get_student_schedule(
    UserId student_id,
    time_t start,
    time_t end,
    StudentBookingView *out,
    size_t capacity,
    size_t *out_count
);

int service_get_teacher_schedule(
    UserId teacher_id,
    time_t start,
    time_t end,
    TeacherSlotView *out,
    size_t capacity,
    size_t *out_count
);

int service_get_slot_bookings(
    UserId teacher_id,
    SlotId slot_id,
    SlotBookingView *out,
    size_t capacity,
    size_t *out_count
);

int service_get_teacher_cancellations(
    UserId teacher_id,
    CancellationView *out,
    size_t capacity,
    size_t *out_count,
    bool *truncated
);

int service_get_teacher_history(
    UserId teacher_id,
    time_t now,
    TeacherHistoryView *out,
    size_t capacity,
    size_t *out_count
);

#endif
