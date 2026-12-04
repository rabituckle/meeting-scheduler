
#ifndef STORE_H
#define STORE_H

#include "models.h"

#include <stddef.h>
#include <stdbool.h>

/* Giới hạn chỉ áp dụng cho bản lưu trữ RAM của CP2. */
#define STORE_MAX_USERS     100
#define STORE_MAX_SLOTS     200
#define STORE_MAX_BOOKINGS  500
#define STORE_MAX_MINUTES   500

int store_init(void);
void store_shutdown(void);

/* USERS */
int store_user_insert(const User *user, UserId *out_id);
bool store_user_get_by_id(UserId id, User *out_user);
bool store_user_get_by_username(const char *username, User *out_user);
bool store_user_list(User *out, size_t capacity, size_t *out_count);
int store_user_update_password(
    UserId id,
    const char *new_password
);

/* SLOTS */
int store_slot_insert(const Slot *slot, SlotId *out_id);
bool store_slot_get_by_id(SlotId id, Slot *out_slot);
int store_slot_update(const Slot *slot);
bool store_slot_list(Slot *out, size_t capacity, size_t *out_count);

/* BOOKINGS */
int store_booking_insert(const Booking *booking, BookingId *out_id);
bool store_booking_get_by_id(BookingId id, Booking *out_booking);
int store_booking_update(const Booking *booking);
bool store_booking_list(
    Booking *out,
    size_t capacity,
    size_t *out_count
);

/* MINUTES */
bool store_minutes_get_by_booking(
    BookingId booking_id,
    Minutes *out_minutes
);
int store_minutes_upsert(const Minutes *minutes);

#endif
