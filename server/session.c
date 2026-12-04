
#include "session.h"

#include <pthread.h>
#include <stddef.h>

/*
 * Mỗi tài khoản chỉ được đăng nhập trên một connection.
 * Bảng này được dùng chung giữa các client threads.
 */

typedef struct {
    bool used;
    UserId user_id;
    Session *owner;
} ActiveSession;

static ActiveSession active_sessions[MAX_CLIENTS];

/* Bảo vệ bảng active_sessions */
static pthread_mutex_t session_mutex = PTHREAD_MUTEX_INITIALIZER;

void session_init(Session *session)
{
    if (session == NULL) {
        return;
    }

    session->state = SESSION_CONNECTED;
    session->user_id = 0;
    session->role = ROLE_STUDENT;
}

int session_login(Session *session, UserId user_id, Role role)
{
    if (session == NULL || user_id <= 0 ||
        (role != ROLE_STUDENT && role != ROLE_TEACHER)) {
        return SESSION_INVALID_STATE;
    }

    pthread_mutex_lock(&session_mutex);

    if (session->state != SESSION_CONNECTED) {
        pthread_mutex_unlock(&session_mutex);
        return SESSION_INVALID_STATE;
    }

    int free_index = -1;

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!active_sessions[i].used) {
            if (free_index == -1) {
                free_index = i;
            }
            continue;
        }

        if (active_sessions[i].user_id == user_id) {
            pthread_mutex_unlock(&session_mutex);
            return SESSION_ALREADY_LOGGED_IN;
        }
    }

    if (free_index == -1) {
        pthread_mutex_unlock(&session_mutex);
        return SESSION_REGISTRY_FULL;
    }

    active_sessions[free_index].used = true;
    active_sessions[free_index].user_id = user_id;
    active_sessions[free_index].owner = session;

    session->user_id = user_id;
    session->role = role;
    session->state = (role == ROLE_STUDENT)
        ? SESSION_STUDENT
        : SESSION_TEACHER;

    pthread_mutex_unlock(&session_mutex);

    return SESSION_OK;
}

void session_logout(Session *session)
{
    if (session == NULL) {
        return;
    }

    pthread_mutex_lock(&session_mutex);

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (active_sessions[i].used &&
            active_sessions[i].owner == session) {

            active_sessions[i].used = false;
            active_sessions[i].user_id = 0;
            active_sessions[i].owner = NULL;
            break;
        }
    }

    if (session->state != SESSION_CLOSED) {
        session->state = SESSION_CONNECTED;
        session->user_id = 0;
        session->role = ROLE_STUDENT;
    }

    pthread_mutex_unlock(&session_mutex);
}

void session_close(Session *session)
{
    if (session == NULL) {
        return;
    }

    pthread_mutex_lock(&session_mutex);

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (active_sessions[i].used &&
            active_sessions[i].owner == session) {

            active_sessions[i].used = false;
            active_sessions[i].user_id = 0;
            active_sessions[i].owner = NULL;
            break;
        }
    }

    session->state = SESSION_CLOSED;
    session->user_id = 0;

    pthread_mutex_unlock(&session_mutex);
}

bool session_is_authenticated(const Session *session)
{
    if (session == NULL) {
        return false;
    }

    return session->state == SESSION_STUDENT ||
           session->state == SESSION_TEACHER;
}

bool session_has_role(const Session *session, Role role)
{
    if (!session_is_authenticated(session)) {
        return false;
    }

    return session->role == role;
}