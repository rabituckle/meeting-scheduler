#include "store.h"

#include <string.h>
#include <ctype.h>
#include <stdio.h>

/* Dữ liệu được giữ hoàn toàn nội bộ trong Store. */
static User users[STORE_MAX_USERS];
static size_t user_count = 0;

static Slot slots[STORE_MAX_SLOTS];
static size_t slot_count = 0;

static Booking bookings[STORE_MAX_BOOKINGS];
static size_t booking_count = 0;

static Minutes minutes_list[STORE_MAX_MINUTES];
static size_t minutes_count = 0;

/* Bộ sinh ID độc lập, không phụ thuộc số phần tử hiện tại. */
static UserId next_user_id = 1;
static SlotId next_slot_id = 1;
static BookingId next_booking_id = 1;

/* So sánh username không phân biệt chữ hoa/thường. */
static bool username_equal(const char *a, const char *b) {
    if (a == NULL || b == NULL) {
        return false;
    }

    while (*a != '\0' && *b != '\0') {
        unsigned char ca = (unsigned char)*a;
        unsigned char cb = (unsigned char)*b;

        if (tolower(ca) != tolower(cb)) {
            return false;
        }

        a++;
        b++;
    }

    return *a == '\0' && *b == '\0';
}

/* ---------- INITIALIZATION ---------- */

int store_init(void) {
    return ERR_SUCCESS;
}

void store_shutdown(void) {
    /*
     * RAM không cần giải phóng tài nguyên.
     * PostgreSQL implementation sẽ đóng connection tại đây.
     */
}

/* ---------- USERS ---------- */

int store_user_insert(const User *user, UserId *out_id) {
    if (user == NULL || out_id == NULL) {
        return ERR_INVALID_FIELD;
    }

    if (user_count >= STORE_MAX_USERS) {
        return ERR_FULL;
    }

    for (size_t i = 0; i < user_count; i++) {
        if (username_equal(users[i].username, user->username)) {
            return ERR_USER_EXISTS;
        }
    }

    User new_user = *user;
    new_user.id = next_user_id++;

    users[user_count] = new_user;
    user_count++;

    *out_id = new_user.id;

    return ERR_SUCCESS;
}

int store_user_update_password(
    UserId id,
    const char *new_password
) {
    if (new_password == NULL) {
        return ERR_INVALID_FIELD;
    }

    for (size_t i = 0; i < user_count; i++) {
        if (users[i].id == id) {
            snprintf(
                users[i].password,
                sizeof(users[i].password),
                "%s",
                new_password
            );

            return ERR_SUCCESS;
        }
    }

    return ERR_USER_NOT_FOUND;
}

bool store_user_get_by_id(UserId id, User *out_user) {
    if (out_user == NULL) {
        return false;
    }

    for (size_t i = 0; i < user_count; i++) {
        if (users[i].id == id) {
            *out_user = users[i];
            return true;
        }
    }

    return false;
}

bool store_user_get_by_username(
    const char *username,
    User *out_user
) {
    if (username == NULL || out_user == NULL) {
        return false;
    }

    for (size_t i = 0; i < user_count; i++) {
        if (username_equal(users[i].username, username)) {
            *out_user = users[i];
            return true;
        }
    }

    return false;
}

bool store_user_list(
    User *out_users,
    size_t capacity,
    size_t *out_count
) {
    if (out_count == NULL) {
        return false;
    }

    *out_count = user_count;

    if (user_count > capacity ||
        (user_count > 0 && out_users == NULL)) {
        return false;
    }

    if (user_count > 0) {
        memcpy(
            out_users,
            users,
            user_count * sizeof(User)
        );
    }

    return true;
}

/* ---------- SLOTS ---------- */

int store_slot_insert(const Slot *slot, SlotId *out_id) {
    if (slot == NULL || out_id == NULL) {
        return ERR_INVALID_FIELD;
    }

    if (slot_count >= STORE_MAX_SLOTS) {
        return ERR_FULL;
    }

    Slot new_slot = *slot;
    new_slot.id = next_slot_id++;

    slots[slot_count] = new_slot;
    slot_count++;

    *out_id = new_slot.id;

    return ERR_SUCCESS;
}

bool store_slot_get_by_id(SlotId id, Slot *out_slot) {
    if (out_slot == NULL) {
        return false;
    }

    for (size_t i = 0; i < slot_count; i++) {
        if (slots[i].id == id) {
            *out_slot = slots[i];
            return true;
        }
    }

    return false;
}

int store_slot_update(const Slot *slot) {
    if (slot == NULL) {
        return ERR_INVALID_FIELD;
    }

    for (size_t i = 0; i < slot_count; i++) {
        if (slots[i].id == slot->id) {
            slots[i] = *slot;
            return ERR_SUCCESS;
        }
    }

    return ERR_SLOT_NOT_FOUND;
}

bool store_slot_list(
    Slot *out_slots,
    size_t capacity,
    size_t *out_count
) {
    if (out_count == NULL) {
        return false;
    }

    *out_count = slot_count;

    if (slot_count > capacity ||
        (slot_count > 0 && out_slots == NULL)) {
        return false;
    }

    if (slot_count > 0) {
        memcpy(
            out_slots,
            slots,
            slot_count * sizeof(Slot)
        );
    }

    return true;
}

/* ---------- BOOKINGS ---------- */

int store_booking_insert(
    const Booking *booking,
    BookingId *out_id
) {
    if (booking == NULL || out_id == NULL) {
        return ERR_INVALID_FIELD;
    }

    if (booking_count >= STORE_MAX_BOOKINGS) {
        return ERR_FULL;
    }

    Booking new_booking = *booking;
    new_booking.id = next_booking_id++;

    bookings[booking_count] = new_booking;
    booking_count++;

    *out_id = new_booking.id;

    return ERR_SUCCESS;
}

bool store_booking_get_by_id(
    BookingId id,
    Booking *out_booking
) {
    if (out_booking == NULL) {
        return false;
    }

    for (size_t i = 0; i < booking_count; i++) {
        if (bookings[i].id == id) {
            *out_booking = bookings[i];
            return true;
        }
    }

    return false;
}

int store_booking_update(const Booking *booking) {
    if (booking == NULL) {
        return ERR_INVALID_FIELD;
    }

    for (size_t i = 0; i < booking_count; i++) {
        if (bookings[i].id == booking->id) {
            bookings[i] = *booking;
            return ERR_SUCCESS;
        }
    }

    return ERR_BOOKING_NOT_FOUND;
}

bool store_booking_list(
    Booking *out_bookings,
    size_t capacity,
    size_t *out_count
) {
    if (out_count == NULL) {
        return false;
    }

    *out_count = booking_count;

    if (booking_count > capacity ||
        (booking_count > 0 && out_bookings == NULL)) {
        return false;
    }

    if (booking_count > 0) {
        memcpy(
            out_bookings,
            bookings,
            booking_count * sizeof(Booking)
        );
    }

    return true;
}

/* ---------- MINUTES ---------- */

bool store_minutes_get_by_booking(
    BookingId booking_id,
    Minutes *out_minutes
) {
    if (out_minutes == NULL) {
        return false;
    }

    for (size_t i = 0; i < minutes_count; i++) {
        if (minutes_list[i].booking_id == booking_id) {
            *out_minutes = minutes_list[i];
            return true;
        }
    }

    return false;
}

int store_minutes_upsert(const Minutes *minutes) {
    if (minutes == NULL) {
        return ERR_INVALID_FIELD;
    }

    /* Nếu đã có biên bản thì cập nhật. */
    for (size_t i = 0; i < minutes_count; i++) {
        if (minutes_list[i].booking_id == minutes->booking_id) {
            minutes_list[i] = *minutes;
            return ERR_SUCCESS;
        }
    }

    /* Nếu chưa có thì tạo mới. */
    if (minutes_count >= STORE_MAX_MINUTES) {
        return ERR_FULL;
    }

    minutes_list[minutes_count] = *minutes;
    minutes_count++;

    return ERR_SUCCESS;
}