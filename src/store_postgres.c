#include "store.h"

#include <libpq-fe.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static PGconn *db = NULL;

/* =========================================================
 * INTERNAL HELPERS
 * ========================================================= */

static bool db_ready(void) {
    return db != NULL && PQstatus(db) == CONNECTION_OK;
}

static PGresult *exec_params(
    const char *sql,
    int n_params,
    const char *const *params
) {
    if (!db_ready()) {
        return NULL;
    }

    return PQexecParams(
        db,
        sql,
        n_params,
        NULL,
        params,
        NULL,
        NULL,
        0
    );
}

static int db_error(PGresult *res, int default_error) {
    if (res == NULL) {
        return ERR_INTERNAL;
    }

    const char *state = PQresultErrorField(res, PG_DIAG_SQLSTATE);

    if (state != NULL) {
        if (strcmp(state, "23505") == 0) {
            return ERR_USER_EXISTS;
        }

        if (strcmp(state, "23P01") == 0) {
            return ERR_SLOT_OVERLAP;
        }
    }

    return default_error;
}

static bool parse_i64(const char *value, int64_t *out) {
    if (value == NULL || out == NULL) {
        return false;
    }

    char *end = NULL;
    long long parsed = strtoll(value, &end, 10);

    if (end == value || *end != '\0') {
        return false;
    }

    *out = (int64_t)parsed;
    return true;
}

static bool parse_int(const char *value, int *out) {
    int64_t parsed;

    if (!parse_i64(value, &parsed) ||
        parsed < -2147483647LL - 1 ||
        parsed > 2147483647LL) {
        return false;
    }

    *out = (int)parsed;
    return true;
}

static bool parse_time(const char *value, time_t *out) {
    int64_t parsed;

    if (!parse_i64(value, &parsed)) {
        return false;
    }

    *out = (time_t)parsed;
    return true;
}

static const char *role_to_text(Role role) {
    switch (role) {
        case ROLE_STUDENT: return "student";
        case ROLE_TEACHER: return "teacher";
        default: return NULL;
    }
}

static bool text_to_role(const char *value, Role *out) {
    if (strcmp(value, "student") == 0) {
        *out = ROLE_STUDENT;
        return true;
    }

    if (strcmp(value, "teacher") == 0) {
        *out = ROLE_TEACHER;
        return true;
    }

    return false;
}

static const char *slot_type_to_text(SlotType type) {
    switch (type) {
        case SLOT_INDIVIDUAL: return "individual";
        case SLOT_GROUP: return "group";
        case SLOT_BOTH: return "both";
        default: return NULL;
    }
}

static bool text_to_slot_type(const char *value, SlotType *out) {
    if (strcmp(value, "individual") == 0) {
        *out = SLOT_INDIVIDUAL;
        return true;
    }

    if (strcmp(value, "group") == 0) {
        *out = SLOT_GROUP;
        return true;
    }

    if (strcmp(value, "both") == 0) {
        *out = SLOT_BOTH;
        return true;
    }

    return false;
}

static const char *booking_mode_to_text(BookingMode mode) {
    switch (mode) {
        case BOOKING_INDIVIDUAL: return "individual";
        case BOOKING_GROUP: return "group";
        default: return NULL;
    }
}

static bool text_to_booking_mode(
    const char *value,
    BookingMode *out
) {
    if (strcmp(value, "individual") == 0) {
        *out = BOOKING_INDIVIDUAL;
        return true;
    }

    if (strcmp(value, "group") == 0) {
        *out = BOOKING_GROUP;
        return true;
    }

    return false;
}

static const char *booking_status_to_text(BookingStatus status) {
    switch (status) {
        case BOOKING_ACTIVE: return "active";
        case BOOKING_CANCELLED: return "cancelled";
        default: return NULL;
    }
}

static bool text_to_booking_status(
    const char *value,
    BookingStatus *out
) {
    if (strcmp(value, "active") == 0) {
        *out = BOOKING_ACTIVE;
        return true;
    }

    if (strcmp(value, "cancelled") == 0) {
        *out = BOOKING_CANCELLED;
        return true;
    }

    return false;
}

static bool parse_user(PGresult *res, int row, User *out) {
    int64_t id;

    if (!parse_i64(PQgetvalue(res, row, 0), &id)) {
        return false;
    }

    memset(out, 0, sizeof(*out));

    out->id = id;

    snprintf(
        out->username,
        sizeof(out->username),
        "%s",
        PQgetvalue(res, row, 1)
    );

    snprintf(
        out->password,
        sizeof(out->password),
        "%s",
        PQgetvalue(res, row, 2)
    );

    snprintf(
        out->name,
        sizeof(out->name),
        "%s",
        PQgetvalue(res, row, 3)
    );

    return text_to_role(PQgetvalue(res, row, 4), &out->role);
}

static bool parse_slot(PGresult *res, int row, Slot *out) {
    int64_t id, teacher_id;

    if (!parse_i64(PQgetvalue(res, row, 0), &id) ||
        !parse_i64(PQgetvalue(res, row, 1), &teacher_id)) {
        return false;
    }

    memset(out, 0, sizeof(*out));

    out->id = id;
    out->teacher_id = teacher_id;

    return parse_time(PQgetvalue(res, row, 2), &out->start_time) &&
           parse_time(PQgetvalue(res, row, 3), &out->end_time) &&
           text_to_slot_type(PQgetvalue(res, row, 4), &out->type) &&
           parse_int(PQgetvalue(res, row, 5), &out->max_size);
}

static bool parse_booking(
    PGresult *res,
    int row,
    Booking *out
) {
    int64_t id, slot_id, student_id;

    if (!parse_i64(PQgetvalue(res, row, 0), &id) ||
        !parse_i64(PQgetvalue(res, row, 1), &slot_id) ||
        !parse_i64(PQgetvalue(res, row, 2), &student_id)) {
        return false;
    }

    memset(out, 0, sizeof(*out));

    out->id = id;
    out->slot_id = slot_id;
    out->student_id = student_id;

    out->has_cancelled_slot_time = !PQgetisnull(res, row, 7) &&
                                   !PQgetisnull(res, row, 8);
    if (out->has_cancelled_slot_time &&
        (!parse_time(PQgetvalue(res, row, 7), &out->cancelled_slot_start) ||
         !parse_time(PQgetvalue(res, row, 8), &out->cancelled_slot_end))) {
        return false;
    }

    return text_to_booking_mode(
               PQgetvalue(res, row, 3),
               &out->mode
           ) &&
           text_to_booking_status(
               PQgetvalue(res, row, 4),
               &out->status
           ) &&
           parse_time(
               PQgetvalue(res, row, 5),
               &out->created_at
           ) &&
           (PQgetisnull(res, row, 6)
                ? (out->cancelled_at = 0, true)
                : parse_time(
                      PQgetvalue(res, row, 6),
                      &out->cancelled_at
                  ));
}

static const char *USER_COLUMNS =
    "id, username, password, display_name, role";

static const char *SLOT_COLUMNS =
    "id, teacher_id, start_ts, end_ts, type, max_size";

static const char *BOOKING_COLUMNS =
    "id, slot_id, student_id, mode, status, created_at, cancelled_at, "
    "cancelled_slot_start_ts, cancelled_slot_end_ts";

/* =========================================================
 * LIFECYCLE
 * ========================================================= */

int store_init(void) {
    if (db_ready()) {
        return ERR_SUCCESS;
    }

    const char *password = getenv("MEETING_DB_PASSWORD");

    if (password == NULL) {
        fprintf(stderr, "MEETING_DB_PASSWORD is not set.\n");
        return ERR_INTERNAL;
    }

    const char *keys[] = {
        "host",
        "port",
        "dbname",
        "user",
        "password",
        NULL
    };

    const char *values[] = {
        "127.0.0.1",
        "5433",
        "meeting_scheduler",
        "meeting_app",
        password,
        NULL
    };

    db = PQconnectdbParams(keys, values, 0);

    if (!db_ready()) {
        fprintf(
            stderr,
            "PostgreSQL connection failed: %s",
            db != NULL ? PQerrorMessage(db) : "out of memory\n"
        );

        if (db != NULL) {
            PQfinish(db);
            db = NULL;
        }

        return ERR_INTERNAL;
    }

    return ERR_SUCCESS;
}

void store_shutdown(void) {
    if (db != NULL) {
        PQfinish(db);
        db = NULL;
    }
}

/* =========================================================
 * USERS
 * ========================================================= */


int store_user_insert(const User *user, UserId *out_id) {
    if (user == NULL || out_id == NULL || !db_ready()) {
        return ERR_INVALID_FIELD;
    }

    const char *role = role_to_text(user->role);

    if (role == NULL) {
        return ERR_INVALID_FIELD;
    }

    char id_buf[32];
    char created_at_buf[32];

    snprintf(created_at_buf, sizeof(created_at_buf),
             "%lld", (long long)time(NULL));

    const char *params[] = {
        user->username,
        user->password,
        user->name,
        role,
        created_at_buf
    };

    PGresult *res = exec_params(
        "INSERT INTO users (username, password, display_name, role, created_at) "
        "VALUES ($1, $2, $3, $4, $5) RETURNING id",
        5,
        params
    );

    if (res == NULL) {
        return ERR_INTERNAL;
    }

    if (PQresultStatus(res) != PGRES_TUPLES_OK ||
        PQntuples(res) != 1) {
        int error = db_error(res, ERR_INTERNAL);
        PQclear(res);
        return error;
    }

    snprintf(id_buf, sizeof(id_buf), "%s", PQgetvalue(res, 0, 0));

    *out_id = (UserId)strtoll(id_buf, NULL, 10);

    PQclear(res);

    return ERR_SUCCESS;
}
int store_user_update_password(
    UserId id,
    const char *new_password
) {
    if (new_password == NULL || !db_ready()) {
        return ERR_INVALID_FIELD;
    }

    char id_text[32];

    snprintf(
        id_text,
        sizeof(id_text),
        "%lld",
        (long long)id
    );

    const char *params[] = {
        new_password,
        id_text
    };

    PGresult *res = exec_params(
        "UPDATE users SET password = $1 WHERE id = $2",
        2,
        params
    );

    if (res == NULL) {
        return ERR_INTERNAL;
    }

    bool ok = PQresultStatus(res) == PGRES_COMMAND_OK;
    char *affected = PQcmdTuples(res);

    bool updated = ok && affected != NULL &&
                   strcmp(affected, "1") == 0;

    PQclear(res);

    if (!ok) {
        return ERR_INTERNAL;
    }

    return updated ? ERR_SUCCESS : ERR_USER_NOT_FOUND;
}
bool store_user_get_by_id(UserId id, User *out_user) {
    if (out_user == NULL || !db_ready()) {
        return false;
    }

    char id_text[32];
    snprintf(id_text, sizeof(id_text), "%lld", (long long)id);

    const char *params[] = { id_text };

    char sql[256];
    snprintf(
        sql,
        sizeof(sql),
        "SELECT %s FROM users WHERE id = $1",
        USER_COLUMNS
    );

    PGresult *res = exec_params(sql, 1, params);

    if (res == NULL) {
        return false;
    }

    bool ok = PQresultStatus(res) == PGRES_TUPLES_OK &&
              PQntuples(res) == 1 &&
              parse_user(res, 0, out_user);

    PQclear(res);
    return ok;
}

bool store_user_get_by_username(
    const char *username,
    User *out_user
) {
    if (username == NULL || out_user == NULL || !db_ready()) {
        return false;
    }

    const char *params[] = { username };

    char sql[256];
    snprintf(
        sql,
        sizeof(sql),
        "SELECT %s FROM users WHERE LOWER(username) = LOWER($1)",
        USER_COLUMNS
    );

    PGresult *res = exec_params(sql, 1, params);

    if (res == NULL) {
        return false;
    }

    bool ok = PQresultStatus(res) == PGRES_TUPLES_OK &&
              PQntuples(res) == 1 &&
              parse_user(res, 0, out_user);

    PQclear(res);
    return ok;
}

bool store_user_list(
    User *out,
    size_t capacity,
    size_t *out_count
) {
    if (out_count == NULL || !db_ready()) {
        return false;
    }

    char sql[256];
    snprintf(
        sql,
        sizeof(sql),
        "SELECT %s FROM users ORDER BY id",
        USER_COLUMNS
    );

    PGresult *res = PQexec(db, sql);

    if (res == NULL || PQresultStatus(res) != PGRES_TUPLES_OK) {
        if (res != NULL) PQclear(res);
        return false;
    }

    size_t count = (size_t)PQntuples(res);
    *out_count = count;

    if (count > capacity || (count > 0 && out == NULL)) {
        PQclear(res);
        return false;
    }

    for (size_t i = 0; i < count; i++) {
        if (!parse_user(res, (int)i, &out[i])) {
            PQclear(res);
            return false;
        }
    }

    PQclear(res);
    return true;
}

/* =========================================================
 * SLOTS
 * ========================================================= */

int store_slot_insert(const Slot *slot, SlotId *out_id) {
    if (slot == NULL || out_id == NULL || !db_ready()) {
        return ERR_INVALID_FIELD;
    }

    const char *type = slot_type_to_text(slot->type);

    if (type == NULL) {
        return ERR_INVALID_FIELD;
    }

    char teacher_id[32], start[32], end[32], max_size[16];

    snprintf(teacher_id, sizeof(teacher_id), "%lld",
             (long long)slot->teacher_id);
    snprintf(start, sizeof(start), "%lld", (long long)slot->start_time);
    snprintf(end, sizeof(end), "%lld", (long long)slot->end_time);
    snprintf(max_size, sizeof(max_size), "%d", slot->max_size);

    const char *params[] = {
        teacher_id, start, end, type, max_size
    };

    PGresult *res = exec_params(
        "INSERT INTO slots "
        "(teacher_id, start_ts, end_ts, type, max_size) "
        "VALUES ($1, $2, $3, $4, $5) RETURNING id",
        5,
        params
    );

    if (res == NULL) return ERR_INTERNAL;

    if (PQresultStatus(res) != PGRES_TUPLES_OK ||
        PQntuples(res) != 1) {
        int error = db_error(res, ERR_INTERNAL);
        PQclear(res);
        return error;
    }

    int64_t id;
    bool ok = parse_i64(PQgetvalue(res, 0, 0), &id);
    PQclear(res);

    if (!ok) return ERR_INTERNAL;

    *out_id = id;
    return ERR_SUCCESS;
}

bool store_slot_get_by_id(SlotId id, Slot *out_slot) {
    if (out_slot == NULL || !db_ready()) return false;

    char id_text[32];
    snprintf(id_text, sizeof(id_text), "%lld", (long long)id);

    const char *params[] = { id_text };

    char sql[256];
    snprintf(sql, sizeof(sql),
             "SELECT %s FROM slots WHERE id = $1",
             SLOT_COLUMNS);

    PGresult *res = exec_params(sql, 1, params);

    if (res == NULL) return false;

    bool ok = PQresultStatus(res) == PGRES_TUPLES_OK &&
              PQntuples(res) == 1 &&
              parse_slot(res, 0, out_slot);

    PQclear(res);
    return ok;
}

int store_slot_update(const Slot *slot) {
    if (slot == NULL || !db_ready()) return ERR_INVALID_FIELD;

    const char *type = slot_type_to_text(slot->type);
    if (type == NULL) return ERR_INVALID_FIELD;

    char id[32], teacher_id[32], start[32], end[32], max_size[16];

    snprintf(id, sizeof(id), "%lld", (long long)slot->id);
    snprintf(teacher_id, sizeof(teacher_id), "%lld",
             (long long)slot->teacher_id);
    snprintf(start, sizeof(start), "%lld", (long long)slot->start_time);
    snprintf(end, sizeof(end), "%lld", (long long)slot->end_time);
    snprintf(max_size, sizeof(max_size), "%d", slot->max_size);

    const char *params[] = {
        teacher_id, start, end, type, max_size, id
    };

    PGresult *res = exec_params(
        "UPDATE slots SET teacher_id=$1, start_ts=$2, end_ts=$3, "
        "type=$4, max_size=$5 WHERE id=$6",
        6,
        params
    );

    if (res == NULL) return ERR_INTERNAL;

    if (PQresultStatus(res) != PGRES_COMMAND_OK) {
        int error = db_error(res, ERR_INTERNAL);
        PQclear(res);
        return error;
    }

    bool updated = strcmp(PQcmdTuples(res), "0") != 0;
    PQclear(res);

    return updated ? ERR_SUCCESS : ERR_SLOT_NOT_FOUND;
}

bool store_slot_list(
    Slot *out,
    size_t capacity,
    size_t *out_count
) {
    if (out_count == NULL || !db_ready()) return false;

    char sql[256];
    snprintf(sql, sizeof(sql),
             "SELECT %s FROM slots ORDER BY id",
             SLOT_COLUMNS);

    PGresult *res = PQexec(db, sql);

    if (res == NULL || PQresultStatus(res) != PGRES_TUPLES_OK) {
        if (res != NULL) PQclear(res);
        return false;
    }

    size_t count = (size_t)PQntuples(res);
    *out_count = count;

    if (count > capacity || (count > 0 && out == NULL)) {
        PQclear(res);
        return false;
    }

    for (size_t i = 0; i < count; i++) {
        if (!parse_slot(res, (int)i, &out[i])) {
            PQclear(res);
            return false;
        }
    }

    PQclear(res);
    return true;
}

/* =========================================================
 * BOOKINGS
 * ========================================================= */

int store_booking_insert(
    const Booking *booking,
    BookingId *out_id
) {
    if (booking == NULL || out_id == NULL || !db_ready()) {
        return ERR_INVALID_FIELD;
    }

    const char *mode = booking_mode_to_text(booking->mode);
    const char *status = booking_status_to_text(booking->status);

    if (mode == NULL || status == NULL) return ERR_INVALID_FIELD;

    char slot_id[32], student_id[32], created_at[32];

    snprintf(slot_id, sizeof(slot_id), "%lld",
             (long long)booking->slot_id);
    snprintf(student_id, sizeof(student_id), "%lld",
             (long long)booking->student_id);
    snprintf(created_at, sizeof(created_at), "%lld",
             (long long)booking->created_at);

    const char *params[] = {
        slot_id, student_id, mode, status, created_at
    };

    PGresult *res = exec_params(
        "INSERT INTO bookings "
        "(slot_id, student_id, mode, status, created_at) "
        "VALUES ($1, $2, $3, $4, $5) RETURNING id",
        5,
        params
    );

    if (res == NULL) return ERR_INTERNAL;

    if (PQresultStatus(res) != PGRES_TUPLES_OK ||
        PQntuples(res) != 1) {
        const char *state = PQresultErrorField(res, PG_DIAG_SQLSTATE);

        int error = ERR_INTERNAL;

        if (state != NULL && strcmp(state, "23505") == 0) {
            error = ERR_ALREADY_BOOKED;
        }

        PQclear(res);
        return error;
    }

    int64_t id;
    bool ok = parse_i64(PQgetvalue(res, 0, 0), &id);
    PQclear(res);

    if (!ok) return ERR_INTERNAL;

    *out_id = id;
    return ERR_SUCCESS;
}

bool store_booking_get_by_id(
    BookingId id,
    Booking *out_booking
) {
    if (out_booking == NULL || !db_ready()) return false;

    char id_text[32];
    snprintf(id_text, sizeof(id_text), "%lld", (long long)id);

    const char *params[] = { id_text };

    char sql[256];
    snprintf(sql, sizeof(sql),
             "SELECT %s FROM bookings WHERE id=$1",
             BOOKING_COLUMNS);

    PGresult *res = exec_params(sql, 1, params);

    if (res == NULL) return false;

    bool ok = PQresultStatus(res) == PGRES_TUPLES_OK &&
              PQntuples(res) == 1 &&
              parse_booking(res, 0, out_booking);

    PQclear(res);
    return ok;
}

int store_booking_update(const Booking *booking) {
    if (booking == NULL || !db_ready()) return ERR_INVALID_FIELD;

    const char *mode = booking_mode_to_text(booking->mode);
    const char *status = booking_status_to_text(booking->status);

    if (mode == NULL || status == NULL) return ERR_INVALID_FIELD;

    char id[32], slot_id[32], student_id[32];
    char created_at[32], cancelled_at[32];
    char cancelled_slot_start[32], cancelled_slot_end[32];

    snprintf(id, sizeof(id), "%lld", (long long)booking->id);
    snprintf(slot_id, sizeof(slot_id), "%lld",
             (long long)booking->slot_id);
    snprintf(student_id, sizeof(student_id), "%lld",
             (long long)booking->student_id);
    snprintf(created_at, sizeof(created_at), "%lld",
             (long long)booking->created_at);
    snprintf(cancelled_at, sizeof(cancelled_at), "%lld",
             (long long)booking->cancelled_at);
    snprintf(cancelled_slot_start, sizeof(cancelled_slot_start), "%lld",
             (long long)booking->cancelled_slot_start);
    snprintf(cancelled_slot_end, sizeof(cancelled_slot_end), "%lld",
             (long long)booking->cancelled_slot_end);

    bool cancelled = booking->status == BOOKING_CANCELLED;
    bool has_snapshot = cancelled && booking->has_cancelled_slot_time;
    const char *params[] = {
        slot_id, student_id, mode, status,
        created_at,
        cancelled ? cancelled_at : NULL,
        has_snapshot ? cancelled_slot_start : NULL,
        has_snapshot ? cancelled_slot_end : NULL,
        id
    };

    PGresult *res = exec_params(
        "UPDATE bookings SET slot_id=$1, student_id=$2, mode=$3, "
        "status=$4, created_at=$5, cancelled_at=$6, "
        "cancelled_slot_start_ts=$7, cancelled_slot_end_ts=$8 WHERE id=$9",
        9,
        params
    );

    if (res == NULL) return ERR_INTERNAL;

    if (PQresultStatus(res) != PGRES_COMMAND_OK) {
        int error = db_error(res, ERR_INTERNAL);
        PQclear(res);
        return error;
    }

    bool updated = strcmp(PQcmdTuples(res), "0") != 0;
    PQclear(res);

    return updated ? ERR_SUCCESS : ERR_BOOKING_NOT_FOUND;
}

bool store_booking_list(
    Booking *out,
    size_t capacity,
    size_t *out_count
) {
    if (out_count == NULL || !db_ready()) return false;

    char sql[256];
    snprintf(sql, sizeof(sql),
             "SELECT %s FROM bookings ORDER BY id",
             BOOKING_COLUMNS);

    PGresult *res = PQexec(db, sql);

    if (res == NULL || PQresultStatus(res) != PGRES_TUPLES_OK) {
        if (res != NULL) PQclear(res);
        return false;
    }

    size_t count = (size_t)PQntuples(res);
    *out_count = count;

    if (count > capacity || (count > 0 && out == NULL)) {
        PQclear(res);
        return false;
    }

    for (size_t i = 0; i < count; i++) {
        if (!parse_booking(res, (int)i, &out[i])) {
            PQclear(res);
            return false;
        }
    }

    PQclear(res);
    return true;
}

/* =========================================================
 * MINUTES
 * ========================================================= */

bool store_minutes_get_by_booking(
    BookingId booking_id,
    Minutes *out_minutes
) {
    if (out_minutes == NULL || !db_ready()) return false;

    char id[32];
    snprintf(id, sizeof(id), "%lld", (long long)booking_id);

    const char *params[] = { id };

    PGresult *res = exec_params(
        "SELECT booking_id, content, updated_at "
        "FROM minutes WHERE booking_id=$1",
        1,
        params
    );

    if (res == NULL) return false;

    bool ok = false;

    if (PQresultStatus(res) == PGRES_TUPLES_OK &&
        PQntuples(res) == 1) {
        int64_t parsed_id;
        time_t updated_at;

        if (parse_i64(PQgetvalue(res, 0, 0), &parsed_id) &&
            parse_time(PQgetvalue(res, 0, 2), &updated_at)) {
            memset(out_minutes, 0, sizeof(*out_minutes));

            out_minutes->booking_id = parsed_id;
            out_minutes->updated_at = updated_at;

            snprintf(
                out_minutes->content,
                sizeof(out_minutes->content),
                "%s",
                PQgetvalue(res, 0, 1)
            );

            ok = true;
        }
    }

    PQclear(res);
    return ok;
}

int store_minutes_upsert(const Minutes *minutes) {
    if (minutes == NULL || !db_ready()) return ERR_INVALID_FIELD;

    char booking_id[32], updated_at[32];

    snprintf(booking_id, sizeof(booking_id), "%lld",
             (long long)minutes->booking_id);
    snprintf(updated_at, sizeof(updated_at), "%lld",
             (long long)minutes->updated_at);

    const char *params[] = {
        booking_id,
        minutes->content,
        updated_at
    };

    PGresult *res = exec_params(
        "INSERT INTO minutes (booking_id, content, updated_at) "
        "VALUES ($1, $2, $3) "
        "ON CONFLICT (booking_id) DO UPDATE SET "
        "content=EXCLUDED.content, updated_at=EXCLUDED.updated_at",
        3,
        params
    );

    if (res == NULL) return ERR_INTERNAL;

    bool ok = PQresultStatus(res) == PGRES_COMMAND_OK;

    int error = ok ? ERR_SUCCESS : db_error(res, ERR_INTERNAL);
    PQclear(res);

    return error;
}