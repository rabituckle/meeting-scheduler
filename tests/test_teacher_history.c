
#include "../src/services.h"
#include "../src/store.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        printf("[FAIL] %s\n", msg); \
        return 1; \
    } \
} while (0)

static User users[4];
static Slot slots[4];
static Booking bookings[5];
static Minutes minutes_data[2];

static size_t user_count;
static size_t slot_count;
static size_t booking_count;
static size_t minutes_count;

/* ---------- Mock Store API ---------- */

int store_init(void) { return 0; }
void store_shutdown(void) {}

bool store_user_get_by_id(UserId id, User *out)
{
    for (size_t i = 0; i < user_count; i++) {
        if (users[i].id == id) {
            *out = users[i];
            return true;
        }
    }
    return false;
}

bool store_user_get_by_username(const char *username, User *out)
{
    for (size_t i = 0; i < user_count; i++) {
        if (strcmp(users[i].username, username) == 0) {
            *out = users[i];
            return true;
        }
    }
    return false;
}

bool store_user_list(User *out, size_t capacity, size_t *count)
{
    if (user_count > capacity) return false;
    memcpy(out, users, user_count * sizeof(User));
    *count = user_count;
    return true;
}

int store_user_insert(const User *user, UserId *id)
{
    (void)user; (void)id;
    return -1;
}

int store_user_update_password(UserId id, const char *password)
{
    (void)id; (void)password;
    return -1;
}

bool store_slot_get_by_id(SlotId id, Slot *out)
{
    for (size_t i = 0; i < slot_count; i++) {
        if (slots[i].id == id) {
            *out = slots[i];
            return true;
        }
    }
    return false;
}

bool store_slot_list(Slot *out, size_t capacity, size_t *count)
{
    if (slot_count > capacity) return false;
    memcpy(out, slots, slot_count * sizeof(Slot));
    *count = slot_count;
    return true;
}

int store_slot_insert(const Slot *slot, SlotId *id)
{
    (void)slot; (void)id;
    return -1;
}

int store_slot_update(const Slot *slot)
{
    (void)slot;
    return -1;
}

bool store_booking_get_by_id(BookingId id, Booking *out)
{
    for (size_t i = 0; i < booking_count; i++) {
        if (bookings[i].id == id) {
            *out = bookings[i];
            return true;
        }
    }
    return false;
}

bool store_booking_list(
    Booking *out,
    size_t capacity,
    size_t *count
)
{
    if (booking_count > capacity) return false;
    memcpy(out, bookings, booking_count * sizeof(Booking));
    *count = booking_count;
    return true;
}

int store_booking_insert(const Booking *booking, BookingId *id)
{
    (void)booking; (void)id;
    return -1;
}

int store_booking_update(const Booking *booking)
{
    (void)booking;
    return -1;
}

bool store_minutes_get_by_booking(BookingId id, Minutes *out)
{
    for (size_t i = 0; i < minutes_count; i++) {
        if (minutes_data[i].booking_id == id) {
            *out = minutes_data[i];
            return true;
        }
    }
    return false;
}

int store_minutes_upsert(const Minutes *minutes)
{
    (void)minutes;
    return -1;
}

/* ---------- Test data ---------- */

static void setup_data(void)
{
    user_count = 3;
    slot_count = 3;
    booking_count = 4;
    minutes_count = 1;

    users[0] = (User){
        .id = 1,
        .role = ROLE_TEACHER
    };
    strcpy(users[0].username, "teacher01");
    strcpy(users[0].name, "Teacher One");

    users[1] = (User){
        .id = 2,
        .role = ROLE_STUDENT
    };
    strcpy(users[1].username, "student01");
    strcpy(users[1].name, "Student One");

    users[2] = (User){
        .id = 3,
        .role = ROLE_TEACHER
    };
    strcpy(users[2].username, "teacher02");
    strcpy(users[2].name, "Teacher Two");

    slots[0] = (Slot){
        .id = 10,
        .teacher_id = 1,
        .start_time = 1000,
        .end_time = 1100,
        .type = SLOT_INDIVIDUAL,
        .max_size = 1
    };

    slots[1] = (Slot){
        .id = 11,
        .teacher_id = 1,
        .start_time = 2000,
        .end_time = 2100,
        .type = SLOT_INDIVIDUAL,
        .max_size = 1
    };

    slots[2] = (Slot){
        .id = 12,
        .teacher_id = 3,
        .start_time = 3000,
        .end_time = 3100,
        .type = SLOT_INDIVIDUAL,
        .max_size = 1
    };

    bookings[0] = (Booking){
        .id = 100,
        .slot_id = 10,
        .student_id = 2,
        .mode = BOOKING_INDIVIDUAL,
        .status = BOOKING_ACTIVE
    };

    bookings[1] = (Booking){
        .id = 101,
        .slot_id = 11,
        .student_id = 2,
        .mode = BOOKING_INDIVIDUAL,
        .status = BOOKING_ACTIVE
    };

    bookings[2] = (Booking){
        .id = 102,
        .slot_id = 12,
        .student_id = 2,
        .mode = BOOKING_INDIVIDUAL,
        .status = BOOKING_ACTIVE
    };

    bookings[3] = (Booking){
        .id = 103,
        .slot_id = 10,
        .student_id = 2,
        .mode = BOOKING_INDIVIDUAL,
        .status = BOOKING_CANCELLED
    };

    minutes_data[0].booking_id = 100;
    minutes_data[0].updated_at = 1200;
    strcpy(minutes_data[0].content, "Discussed project progress");
}

/* ---------- Tests ---------- */

int main(void)
{
    setup_data();

    TeacherHistoryView history[10];
    size_t count = 0;

    int rc = service_get_teacher_history(
        1,       /* teacher_id */
        2500,    /* now */
        history,
        10,
        &count
    );

    CHECK(rc == ERR_SUCCESS, "Service should return success");
    CHECK(count == 2, "Should return exactly 2 active started bookings");

    CHECK(
        history[0].booking.id == 101,
        "Newest meeting should appear first"
    );

    CHECK(
        history[1].booking.id == 100,
        "Older meeting should appear second"
    );

    CHECK(
        strcmp(history[0].student.name, "Student One") == 0,
        "Student information should be included"
    );

    CHECK(
        !history[0].has_minutes,
        "Booking 101 should not have minutes"
    );

    CHECK(
        history[1].has_minutes,
        "Booking 100 should have minutes"
    );

    CHECK(
        strcmp(
            history[1].minutes.content,
            "Discussed project progress"
        ) == 0,
        "Minutes content should match"
    );

    CHECK(
        history[1].minutes.updated_at == 1200,
        "Minutes updated_at should match"
    );

    /* Student cannot request teacher history. */
    rc = service_get_teacher_history(
        2, 2500, history, 10, &count
    );

    CHECK(
        rc == ERR_FORBIDDEN,
        "Student must not access teacher history"
    );

    /* Zero capacity with matching data must return ERR_FULL. */
    rc = service_get_teacher_history(
        1, 2500, NULL, 0, &count
    );

    CHECK(
        rc == ERR_FULL,
        "Insufficient output capacity should return ERR_FULL"
    );

    printf("[PASS] Teacher history tests passed\n");
    return 0;
}
