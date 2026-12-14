
#include "services.h"
#include "store.h"
#include "password.h"

#include <ctype.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>


/* =========================================================
 * INTERNAL HELPERS
 * ========================================================= */

static bool valid_role(Role role) {
    return role == ROLE_STUDENT || role == ROLE_TEACHER;
}

static bool valid_slot_type(SlotType type) {
    return type == SLOT_INDIVIDUAL ||
           type == SLOT_GROUP ||
           type == SLOT_BOTH;
}

static bool valid_booking_mode(BookingMode mode) {
    return mode == BOOKING_INDIVIDUAL ||
           mode == BOOKING_GROUP;
}

static bool valid_slot_capacity(SlotType type, int max_size) {
    if (type == SLOT_INDIVIDUAL) {
        return max_size == 1;
    }

    if (type == SLOT_GROUP || type == SLOT_BOTH) {
        return max_size >= 2 && max_size <= 50;
    }

    return false;
}

static bool valid_username(const char *username) {
    if (username == NULL) {
        return false;
    }

    size_t len = strlen(username);

    if (len < USERNAME_MIN || len > USERNAME_MAX) {
        return false;
    }

    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)username[i];

        if (!isalnum(c) && c != '_' && c != '.') {
            return false;
        }
    }

    return true;
}
static bool valid_password(const char *password) {
    if (password == NULL) {
        return false;
    }

    size_t len = strlen(password);
    return len >= PASSWORD_MIN && len <= PASSWORD_MAX;
}

static bool valid_name(const char *name) {
    if (name == NULL) {
        return false;
    }

    size_t len = strlen(name);
    return len >= 1 && len <= DISPLAY_NAME_MAX;
}

static bool valid_minutes_content(const char *content) {
    if (content == NULL) {
        return false;
    }

    size_t len = strlen(content);
    return len >= 1 && len <= MINUTES_MAX;
}

static bool get_all_users(User *users, size_t *count) {
    return store_user_list(
        users,
        STORE_MAX_USERS,
        count
    );
}

static bool get_all_slots(Slot *slots, size_t *count) {
    return store_slot_list(
        slots,
        STORE_MAX_SLOTS,
        count
    );
}

static bool get_all_bookings(Booking *bookings, size_t *count) {
    return store_booking_list(
        bookings,
        STORE_MAX_BOOKINGS,
        count
    );
}

static bool is_active_booking(const Booking *booking) {
    return booking->status == BOOKING_ACTIVE;
}

static int count_active_bookings(
    const Booking *bookings,
    size_t booking_count,
    SlotId slot_id
) {
    int count = 0;

    for (size_t i = 0; i < booking_count; i++) {
        if (bookings[i].slot_id == slot_id &&
            is_active_booking(&bookings[i])) {
            count++;
        }
    }

    return count;
}

/*
 * Tìm chế độ đang bị khóa của slot BOTH.
 * Chế độ được quyết định bởi booking active đầu tiên.
 * Khi không còn booking active, slot được mở khóa.
 */
static bool get_locked_mode(
    const Booking *bookings,
    size_t booking_count,
    SlotId slot_id,
    BookingMode *out_mode
) {
    bool found = false;
    time_t earliest_created = 0;
    BookingMode mode = BOOKING_INDIVIDUAL;

    for (size_t i = 0; i < booking_count; i++) {
        const Booking *b = &bookings[i];

        if (b->slot_id != slot_id || !is_active_booking(b)) {
            continue;
        }

        if (!found || b->created_at < earliest_created) {
            found = true;
            earliest_created = b->created_at;
            mode = b->mode;
        }
    }

    if (found && out_mode != NULL) {
        *out_mode = mode;
    }

    return found;
}

static bool find_user_in_list(
    const User *users,
    size_t count,
    UserId id,
    User *out_user
) {
    for (size_t i = 0; i < count; i++) {
        if (users[i].id == id) {
            if (out_user != NULL) {
                *out_user = users[i];
            }
            return true;
        }
    }

    return false;
}

static bool find_slot_in_list(
    const Slot *slots,
    size_t count,
    SlotId id,
    Slot *out_slot
) {
    for (size_t i = 0; i < count; i++) {
        if (slots[i].id == id) {
            if (out_slot != NULL) {
                *out_slot = slots[i];
            }
            return true;
        }
    }

    return false;
}

static bool time_overlaps(
    time_t start1,
    time_t end1,
    time_t start2,
    time_t end2
) {
    /* Khoảng thời gian nửa mở [start, end). */
    return start1 < end2 && end1 > start2;
}

static int validate_teacher(UserId teacher_id) {
    User user;

    if (!store_user_get_by_id(teacher_id, &user)) {
        return ERR_USER_NOT_FOUND;
    }

    if (user.role != ROLE_TEACHER) {
        return ERR_FORBIDDEN;
    }

    return ERR_SUCCESS;
}

static int validate_student(UserId student_id) {
    User user;

    if (!store_user_get_by_id(student_id, &user)) {
        return ERR_USER_NOT_FOUND;
    }

    if (user.role != ROLE_STUDENT) {
        return ERR_FORBIDDEN;
    }

    return ERR_SUCCESS;
}

static int validate_teacher_slot_time(
    UserId teacher_id,
    SlotId excluded_slot_id,
    time_t start,
    time_t end
) {
    Slot slots[STORE_MAX_SLOTS];
    size_t count = 0;

    if (!get_all_slots(slots, &count)) {
        return ERR_INTERNAL;
    }

    for (size_t i = 0; i < count; i++) {
        Slot *slot = &slots[i];

        if (slot->teacher_id != teacher_id ||
            slot->id == excluded_slot_id) {
            continue;
        }

        if (time_overlaps(
                start,
                end,
                slot->start_time,
                slot->end_time
            )) {
            return ERR_SLOT_OVERLAP;
        }
    }

    return ERR_SUCCESS;
}

/* =========================================================
 * LIFECYCLE
 * ========================================================= */

int services_init(void) {
    return store_init();
}

void services_shutdown(void) {
    store_shutdown();
}

/* =========================================================
 * AUTHENTICATION
 * ========================================================= */

bool service_is_username_exists(const char *username) {
    User user;

    if (username == NULL) {
        return false;
    }

    return store_user_get_by_username(username, &user);
}


int register_user(
    const char *username,
    const char *password,
    const char *name,
    Role role,
    UserId *out_user_id
) {
    if (out_user_id == NULL ||
        !valid_username(username) ||
        !valid_password(password) ||
        !valid_name(name) ||
        !valid_role(role)) {
        return ERR_INVALID_FIELD;
    }

    if (service_is_username_exists(username)) {
        return ERR_USER_EXISTS;
    }

    User user = {0};

    strncpy(user.username, username, sizeof(user.username) - 1);
    strncpy(user.name, name, sizeof(user.name) - 1);

    if (password_hash(password, user.password, sizeof(user.password)) != 0) {
        return ERR_INTERNAL;
    }

    user.role = role;

    return store_user_insert(&user, out_user_id);
}

int login_user(
    const char *username,
    const char *password,
    User *out_user
) {
    if (username == NULL ||
        password == NULL ||
        out_user == NULL) {
        return ERR_INVALID_FIELD;
    }

    User user;

    if (!store_user_get_by_username(username, &user)) {
        return ERR_INVALID_AUTH;
    }

    if (password_is_hash(user.password)) {
        /*
         * Tài khoản đã có hash:
         * xác minh bằng SHA-512 crypt.
         */
        if (!password_verify(password, user.password)) {
            return ERR_INVALID_AUTH;
        }
    } else {
        /*
         * Tài khoản cũ đang lưu mật khẩu thô:
         * xác minh rồi nâng cấp lên hash.
         */
        if (!password_equal_constant_time(
                password,
                user.password
            )) {
            return ERR_INVALID_AUTH;
        }

        char new_hash[PASSWORD_STORAGE_LEN];

        if (password_hash(
                password,
                new_hash,
                sizeof(new_hash)
            ) != 0) {
            return ERR_INTERNAL;
        }

        int update_result = store_user_update_password(
            user.id,
            new_hash
        );

        if (update_result != ERR_SUCCESS) {
            return ERR_INTERNAL;
        }

        strncpy(
            user.password,
            new_hash,
            sizeof(user.password) - 1
        );

        user.password[sizeof(user.password) - 1] = '\0';
    }

    *out_user = user;

    return ERR_SUCCESS;
}

/* =========================================================
 * SLOT MANAGEMENT
 * ========================================================= */

int add_slot(
    UserId teacher_id,
    time_t start,
    time_t end,
    SlotType type,
    int max_size,
    time_t now,
    SlotId *out_slot_id
) {
    int result = validate_teacher(teacher_id);

    if (result != ERR_SUCCESS) {
        return result;
    }

    if (out_slot_id == NULL ||
        !valid_slot_type(type) ||
        !valid_slot_capacity(type, max_size)) {
        return ERR_INVALID_FIELD;
    }

    if (start >= end) {
        return ERR_INVALID_TIME;
    }

    if (start <= now) {
        return ERR_TIME_IN_PAST;
    }

    result = validate_teacher_slot_time(
        teacher_id,
        0,
        start,
        end
    );

    if (result != ERR_SUCCESS) {
        return result;
    }

    Slot slot = {0};

    slot.teacher_id = teacher_id;
    slot.start_time = start;
    slot.end_time = end;
    slot.type = type;
    slot.max_size = max_size;

    return store_slot_insert(&slot, out_slot_id);
}

int update_slot(
    UserId teacher_id,
    SlotId slot_id,
    time_t new_start,
    time_t new_end,
    SlotType new_type,
    int new_max_size,
    time_t now
) {
    int result = validate_teacher(teacher_id);

    if (result != ERR_SUCCESS) {
        return result;
    }

    if (!valid_slot_type(new_type) ||
        !valid_slot_capacity(new_type, new_max_size)) {
        return ERR_INVALID_FIELD;
    }

    if (new_start >= new_end) {
        return ERR_INVALID_TIME;
    }

    if (new_start <= now) {
        return ERR_TIME_IN_PAST;
    }

    Slot target;

    if (!store_slot_get_by_id(slot_id, &target)) {
        return ERR_SLOT_NOT_FOUND;
    }

    if (target.teacher_id != teacher_id) {
        return ERR_FORBIDDEN;
    }

    Booking bookings[STORE_MAX_BOOKINGS];
    size_t booking_count = 0;

    if (!get_all_bookings(bookings, &booking_count)) {
        return ERR_INTERNAL;
    }

    if (count_active_bookings(
            bookings,
            booking_count,
            slot_id
        ) > 0) {
        return ERR_SLOT_BOOKED;
    }

    result = validate_teacher_slot_time(
        teacher_id,
        slot_id,
        new_start,
        new_end
    );

    if (result != ERR_SUCCESS) {
        return result;
    }

    target.start_time = new_start;
    target.end_time = new_end;
    target.type = new_type;
    target.max_size = new_max_size;

    return store_slot_update(&target);
}

/* =========================================================
 * BOOKING MANAGEMENT
 * ========================================================= */

int book_slot(
    UserId student_id,
    SlotId slot_id,
    BookingMode mode,
    time_t now,
    BookingId *out_booking_id
) {
    int result = validate_student(student_id);

    if (result != ERR_SUCCESS) {
        return result;
    }

    if (out_booking_id == NULL || !valid_booking_mode(mode)) {
        return ERR_INVALID_FIELD;
    }

    Slot slot;

    if (!store_slot_get_by_id(slot_id, &slot)) {
        return ERR_SLOT_NOT_FOUND;
    }

    if (now >= slot.start_time) {
        return ERR_TIME_IN_PAST;
    }

    Booking bookings[STORE_MAX_BOOKINGS];
    size_t booking_count = 0;

    if (!get_all_bookings(bookings, &booking_count)) {
        return ERR_INTERNAL;
    }

    int active_count = count_active_bookings(
        bookings,
        booking_count,
        slot_id
    );

    /* Kiểm tra loại slot có cho phép chế độ đặt này không. */
    if (slot.type == SLOT_INDIVIDUAL &&
        mode != BOOKING_INDIVIDUAL) {
        return ERR_MODE_NOT_ALLOWED;
    }

    if (slot.type == SLOT_GROUP &&
        mode != BOOKING_GROUP) {
        return ERR_MODE_NOT_ALLOWED;
    }

    /* Slot BOTH bị khóa theo chế độ booking active đầu tiên. */
    if (slot.type == SLOT_BOTH) {
        BookingMode locked_mode;

        if (get_locked_mode(
                bookings,
                booking_count,
                slot_id,
                &locked_mode
            ) && locked_mode != mode) {
            return ERR_MODE_NOT_ALLOWED;
        }
    }

    /* Individual chỉ có một booking active. */
    if (mode == BOOKING_INDIVIDUAL && active_count > 0) {
        return ERR_SLOT_FULL;
    }

    if (active_count >= slot.max_size) {
        return ERR_SLOT_FULL;
    }

    /* Kiểm tra booking trùng của chính sinh viên. */
    for (size_t i = 0; i < booking_count; i++) {
        Booking *b = &bookings[i];

        if (b->student_id == student_id &&
            b->slot_id == slot_id &&
            is_active_booking(b)) {
            return ERR_ALREADY_BOOKED;
        }
    }

    /*
     * Kiểm tra sinh viên có booking active nào khác
     * bị trùng thời gian hay không.
     */
    Slot all_slots[STORE_MAX_SLOTS];
    size_t slot_count = 0;

    if (!get_all_slots(all_slots, &slot_count)) {
        return ERR_INTERNAL;
    }

    for (size_t i = 0; i < booking_count; i++) {
        Booking *b = &bookings[i];

        if (b->student_id != student_id ||
            !is_active_booking(b)) {
            continue;
        }

        Slot other_slot;

        if (!find_slot_in_list(
                all_slots,
                slot_count,
                b->slot_id,
                &other_slot
            )) {
            continue;
        }

        if (time_overlaps(
                slot.start_time,
                slot.end_time,
                other_slot.start_time,
                other_slot.end_time
            )) {
            return ERR_STUDENT_OVERLAP;
        }
    }

    Booking booking = {0};

    booking.slot_id = slot_id;
    booking.student_id = student_id;
    booking.mode = mode;
    booking.status = BOOKING_ACTIVE;
    booking.created_at = now;
    booking.cancelled_at = 0;

    return store_booking_insert(&booking, out_booking_id);
}

int cancel_booking(
    UserId student_id,
    BookingId booking_id,
    time_t now
) {
    int result = validate_student(student_id);

    if (result != ERR_SUCCESS) {
        return result;
    }

    Booking booking;

    if (!store_booking_get_by_id(booking_id, &booking) ||
        booking.student_id != student_id ||
        booking.status != BOOKING_ACTIVE) {
        return ERR_BOOKING_NOT_FOUND;
    }

    Slot slot;

    if (!store_slot_get_by_id(booking.slot_id, &slot)) {
        return ERR_SLOT_NOT_FOUND;
    }

    if (now >= slot.start_time) {
        return ERR_CANNOT_CANCEL;
    }

    booking.status = BOOKING_CANCELLED;
    booking.cancelled_at = now;
    booking.has_cancelled_slot_time = true;
    booking.cancelled_slot_start = slot.start_time;
    booking.cancelled_slot_end = slot.end_time;

    return store_booking_update(&booking);
}

/* =========================================================
 * MINUTES
 * ========================================================= */

int add_minutes(
    UserId teacher_id,
    BookingId booking_id,
    const char *content,
    time_t now
) {
    int result = validate_teacher(teacher_id);

    if (result != ERR_SUCCESS) {
        return result;
    }

    if (!valid_minutes_content(content)) {
        return ERR_INVALID_FIELD;
    }

    Booking booking;

    if (!store_booking_get_by_id(booking_id, &booking) ||
        booking.status != BOOKING_ACTIVE) {
        return ERR_BOOKING_NOT_FOUND;
    }

    Slot slot;

    if (!store_slot_get_by_id(booking.slot_id, &slot)) {
        return ERR_SLOT_NOT_FOUND;
    }

    if (slot.teacher_id != teacher_id) {
        return ERR_FORBIDDEN;
    }

    if (now < slot.start_time) {
        return ERR_MEETING_NOT_STARTED;
    }

    Minutes minutes = {0};

    minutes.booking_id = booking_id;
    minutes.updated_at = now;

    strncpy(
        minutes.content,
        content,
        sizeof(minutes.content) - 1
    );

    return store_minutes_upsert(&minutes);
}

/* =========================================================
 * QUERY: AVAILABLE SLOTS
 * ========================================================= */

int service_get_available_slots(
    time_t now,
    AvailableSlotView *out,
    size_t capacity,
    size_t *out_count
) {
    if (out_count == NULL || (capacity > 0 && out == NULL)) {
        return ERR_INVALID_FIELD;
    }

    User users[STORE_MAX_USERS];
    Slot slots[STORE_MAX_SLOTS];
    Booking bookings[STORE_MAX_BOOKINGS];

    size_t user_count = 0;
    size_t slot_count = 0;
    size_t booking_count = 0;

    if (!get_all_users(users, &user_count) ||
        !get_all_slots(slots, &slot_count) ||
        !get_all_bookings(bookings, &booking_count)) {
        return ERR_INTERNAL;
    }

    size_t count = 0;

    for (size_t i = 0; i < slot_count; i++) {
        Slot *slot = &slots[i];

        if (slot->start_time <= now) {
            continue;
        }

        int active_count = count_active_bookings(
            bookings,
            booking_count,
            slot->id
        );

        if (active_count >= slot->max_size) {
            continue;
        }

        User teacher;

        if (!find_user_in_list(
                users,
                user_count,
                slot->teacher_id,
                &teacher
            )) {
            continue;
        }

        if (teacher.role != ROLE_TEACHER) {
            continue;
        }

        if (count >= capacity) {
            return ERR_FULL;
        }

        AvailableSlotView *view = &out[count];

        memset(view, 0, sizeof(*view));

        view->slot = *slot;
        view->active_count = active_count;

        strncpy(
            view->teacher_name,
            teacher.name,
            sizeof(view->teacher_name) - 1
        );

        BookingMode locked_mode;

        view->mode_locked = get_locked_mode(
            bookings,
            booking_count,
            slot->id,
            &locked_mode
        );

        if (view->mode_locked) {
            view->locked_mode = locked_mode;
        }

        count++;
    }

    *out_count = count;
    return ERR_SUCCESS;
}

/* =========================================================
 * QUERY: STUDENT BOOKINGS
 * ========================================================= */

int service_get_student_bookings(
    UserId student_id,
    StudentBookingView *out,
    size_t capacity,
    size_t *out_count
) {
    if (out_count == NULL || (capacity > 0 && out == NULL)) {
        return ERR_INVALID_FIELD;
    }

    int result = validate_student(student_id);

    if (result != ERR_SUCCESS) {
        return result;
    }

    Slot slots[STORE_MAX_SLOTS];
    Booking bookings[STORE_MAX_BOOKINGS];
    User users[STORE_MAX_USERS];

    size_t slot_count = 0;
    size_t booking_count = 0;
    size_t user_count = 0;

    if (!get_all_slots(slots, &slot_count) ||
        !get_all_bookings(bookings, &booking_count) ||
        !get_all_users(users, &user_count)) {
        return ERR_INTERNAL;
    }

    size_t count = 0;

    for (size_t i = 0; i < booking_count; i++) {
        Booking *booking = &bookings[i];

        if (booking->student_id != student_id ||
            !is_active_booking(booking)) {
            continue;
        }

        Slot slot;
        User teacher;

        if (!find_slot_in_list(
                slots,
                slot_count,
                booking->slot_id,
                &slot
            ) ||
            !find_user_in_list(
                users,
                user_count,
                slot.teacher_id,
                &teacher
            )) {
            continue;
        }

        if (count >= capacity) {
            return ERR_FULL;
        }

        out[count].booking = *booking;
        out[count].slot = slot;

        strncpy(
            out[count].teacher_name,
            teacher.name,
            sizeof(out[count].teacher_name) - 1
        );

        count++;
    }

    *out_count = count;
    return ERR_SUCCESS;
}

/* =========================================================
 * QUERY: STUDENT SCHEDULE
 * ========================================================= */

int service_get_student_schedule(
    UserId student_id,
    time_t start,
    time_t end,
    StudentBookingView *out,
    size_t capacity,
    size_t *out_count
) {
    if (start >= end) {
        return ERR_INVALID_TIME;
    }

    StudentBookingView all[STORE_MAX_BOOKINGS];
    size_t all_count = 0;

    int result = service_get_student_bookings(
        student_id,
        all,
        STORE_MAX_BOOKINGS,
        &all_count
    );

    if (result != ERR_SUCCESS) {
        return result;
    }

    size_t count = 0;

    for (size_t i = 0; i < all_count; i++) {
        if (!time_overlaps(
                all[i].slot.start_time,
                all[i].slot.end_time,
                start,
                end
            )) {
            continue;
        }

        if (count >= capacity || out == NULL) {
            return ERR_FULL;
        }

        out[count++] = all[i];
    }

    if (out_count == NULL) {
        return ERR_INVALID_FIELD;
    }

    *out_count = count;
    return ERR_SUCCESS;
}

/* =========================================================
 * QUERY: TEACHER SCHEDULE
 * ========================================================= */

int service_get_teacher_schedule(
    UserId teacher_id,
    time_t start,
    time_t end,
    TeacherSlotView *out,
    size_t capacity,
    size_t *out_count
) {
    if (out_count == NULL || (capacity > 0 && out == NULL)) {
        return ERR_INVALID_FIELD;
    }

    if (start >= end) {
        return ERR_INVALID_TIME;
    }

    int result = validate_teacher(teacher_id);

    if (result != ERR_SUCCESS) {
        return result;
    }

    Slot slots[STORE_MAX_SLOTS];
    Booking bookings[STORE_MAX_BOOKINGS];

    size_t slot_count = 0;
    size_t booking_count = 0;

    if (!get_all_slots(slots, &slot_count) ||
        !get_all_bookings(bookings, &booking_count)) {
        return ERR_INTERNAL;
    }

    size_t count = 0;

    for (size_t i = 0; i < slot_count; i++) {
        Slot *slot = &slots[i];

        if (slot->teacher_id != teacher_id ||
            !time_overlaps(
                slot->start_time,
                slot->end_time,
                start,
                end
            )) {
            continue;
        }

        if (count >= capacity) {
            return ERR_FULL;
        }

        out[count].slot = *slot;
        out[count].active_count = count_active_bookings(
            bookings,
            booking_count,
            slot->id
        );

        count++;
    }

    *out_count = count;
    return ERR_SUCCESS;
}

/* =========================================================
 * QUERY: BOOKINGS OF A SLOT
 * ========================================================= */

int service_get_slot_bookings(
    UserId teacher_id,
    SlotId slot_id,
    SlotBookingView *out,
    size_t capacity,
    size_t *out_count
) {
    if (out_count == NULL || (capacity > 0 && out == NULL)) {
        return ERR_INVALID_FIELD;
    }

    int result = validate_teacher(teacher_id);

    if (result != ERR_SUCCESS) {
        return result;
    }

    Slot slot;

    if (!store_slot_get_by_id(slot_id, &slot)) {
        return ERR_SLOT_NOT_FOUND;
    }

    if (slot.teacher_id != teacher_id) {
        return ERR_FORBIDDEN;
    }

    Booking bookings[STORE_MAX_BOOKINGS];
    size_t booking_count = 0;

    if (!get_all_bookings(bookings, &booking_count)) {
        return ERR_INTERNAL;
    }

    size_t count = 0;

    for (size_t i = 0; i < booking_count; i++) {
        Booking *booking = &bookings[i];

        if (booking->slot_id != slot_id ||
            !is_active_booking(booking)) {
            continue;
        }

        if (count >= capacity) {
            return ERR_FULL;
        }

        User student;

        if (!store_user_get_by_id(booking->student_id, &student)) {
            continue;
        }

        out[count].booking = *booking;
        out[count].student = student;
        out[count].has_minutes = store_minutes_get_by_booking(
            booking->id,
            &out[count].minutes
        );

        count++;
    }

    *out_count = count;
    return ERR_SUCCESS;
}

/* =========================================================
 * QUERY: TEACHER CANCELLATIONS
 * ========================================================= */

static int compare_cancellations(const void *left, const void *right) {
    const Booking *a = left;
    const Booking *b = right;

    if (a->cancelled_at != b->cancelled_at) {
        return a->cancelled_at > b->cancelled_at ? -1 : 1;
    }
    return (a->id < b->id) - (a->id > b->id);
}

int service_get_teacher_cancellations(
    UserId teacher_id,
    CancellationView *out,
    size_t capacity,
    size_t *out_count,
    bool *truncated
) {
    if (out_count == NULL || truncated == NULL || (capacity > 0 && out == NULL)) {
        return ERR_INVALID_FIELD;
    }

    int result = validate_teacher(teacher_id);
    if (result != ERR_SUCCESS) {
        return result;
    }

    Slot slots[STORE_MAX_SLOTS];
    Booking bookings[STORE_MAX_BOOKINGS];
    User users[STORE_MAX_USERS];

    size_t slot_count, booking_count, user_count;
    if (!get_all_slots(slots, &slot_count) ||
        !get_all_bookings(bookings, &booking_count) ||
        !get_all_users(users, &user_count)) {
        return ERR_INTERNAL;
    }

    qsort(bookings, booking_count, sizeof(bookings[0]), compare_cancellations);
    *out_count = 0;
    *truncated = false;

    for (size_t i = 0; i < booking_count; i++) {
        const Booking *booking = &bookings[i];
        Slot slot;
        if (booking->status != BOOKING_CANCELLED ||
            !find_slot_in_list(slots, slot_count, booking->slot_id, &slot) ||
            slot.teacher_id != teacher_id) {
            continue;
        }

        User student;
        if (!find_user_in_list(users, user_count, booking->student_id, &student)) {
            continue;
        }

        if (*out_count == capacity) {
            *truncated = true;
            break;
        }

        CancellationView *item = &out[*out_count];
        item->booking = *booking;
        memcpy(item->student_name, student.name, sizeof(item->student_name));
        (*out_count)++;
    }
    return ERR_SUCCESS;
}

/* =========================================================
 * QUERY: TEACHER HISTORY
 * ========================================================= */

int service_get_teacher_history(
    UserId teacher_id,
    time_t now,
    TeacherHistoryView *out,
    size_t capacity,
    size_t *out_count
) {
    if (out_count == NULL || (capacity > 0 && out == NULL)) {
        return ERR_INVALID_FIELD;
    }

    int result = validate_teacher(teacher_id);

    if (result != ERR_SUCCESS) {
        return result;
    }

    Slot slots[STORE_MAX_SLOTS];
    Booking bookings[STORE_MAX_BOOKINGS];

    size_t slot_count = 0;
    size_t booking_count = 0;

    if (!get_all_slots(slots, &slot_count) ||
        !get_all_bookings(bookings, &booking_count)) {
        return ERR_INTERNAL;
    }

    size_t count = 0;

    for (size_t i = 0; i < booking_count; i++) {
        Booking *booking = &bookings[i];

        if (!is_active_booking(booking)) {
            continue;
        }

        Slot slot;

        if (!find_slot_in_list(
                slots,
                slot_count,
                booking->slot_id,
                &slot
            )) {
            continue;
        }

        if (slot.teacher_id != teacher_id ||
            slot.start_time > now) {
            continue;
        }

        if (count >= capacity) {
            return ERR_FULL;
        }

        User student;

        if (!store_user_get_by_id(booking->student_id, &student)) {
            continue;
        }

        out[count].booking = *booking;
        out[count].slot = slot;
        out[count].student = student;
        out[count].has_minutes = store_minutes_get_by_booking(
            booking->id,
            &out[count].minutes
        );

        count++;
    }

    /* Sắp xếp start_time giảm dần: mới nhất trước. */
    for (size_t i = 0; i < count; i++) {
        for (size_t j = i + 1; j < count; j++) {
            if (out[j].slot.start_time > out[i].slot.start_time) {
                TeacherHistoryView temp = out[i];
                out[i] = out[j];
                out[j] = temp;
            }
        }
    }

    *out_count = count;
    return ERR_SUCCESS;
}
