
#ifndef SERVER_SESSION_H
#define SERVER_SESSION_H

#include <stdbool.h>

#include "../common/protocol.h"
#include "../src/models.h"

/* Trạng thái của một TCP connection */
typedef enum {
    SESSION_CONNECTED = 0,
    SESSION_STUDENT,
    SESSION_TEACHER,
    SESSION_CLOSED
} SessionState;

/* Session gắn với một client connection */
typedef struct {
    SessionState state;
    UserId user_id;
    Role role;
} Session;

/* Kết quả thao tác session */
#define SESSION_OK                  0
#define SESSION_ALREADY_LOGGED_IN  -1
#define SESSION_REGISTRY_FULL     -2
#define SESSION_INVALID_STATE     -3

/* Khởi tạo session mới */
void session_init(Session *session);

/* Đăng nhập và đăng ký tài khoản vào bảng active sessions */
int session_login(Session *session, UserId user_id, Role role);

/* Đăng xuất nhưng giữ TCP connection */
void session_logout(Session *session);

/* Đóng session và giải phóng tài khoản đang đăng nhập */
void session_close(Session *session);

/* Kiểm tra trạng thái */
bool session_is_authenticated(const Session *session);
bool session_has_role(const Session *session, Role role);

#endif