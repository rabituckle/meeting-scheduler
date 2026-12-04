
#ifndef PROTOCOL_H
#define PROTOCOL_H

/* Network configuration */
#define DEFAULT_PORT       5000
#define MAX_CLIENTS        64

/* JSON Lines framing */
#define MAX_REQ_LINE       16384
#define MAX_RESP_LINE      1048576

/* Application limits */
#define LIST_MAX           200
#define MAX_GROUP_SIZE     50

/* Validation limits */
#define USERNAME_MIN       3
#define USERNAME_MAX       32

#define PASSWORD_MIN       6
#define PASSWORD_MAX       64

#define NAME_MAX           100
#define MINUTES_MAX        2000

/* Connection timeout */
#define CLIENT_TIMEOUT_SEC 10

/* Protocol response codes */
#define PROTO_OK                  200
#define PROTO_BAD_REQUEST         400
#define PROTO_WRONG_STATE         401
#define PROTO_BAD_CREDENTIALS     402
#define PROTO_FORBIDDEN           403
#define PROTO_NOT_FOUND           404
#define PROTO_USERNAME_TAKEN      409
#define PROTO_ALREADY_LOGGED_IN   410
#define PROTO_SLOT_FULL           411
#define PROTO_SLOT_OVERLAP        412
#define PROTO_SLOT_HAS_BOOKINGS   413
#define PROTO_MODE_NOT_ALLOWED    414
#define PROTO_BOOKING_OVERLAP     415
#define PROTO_ALREADY_BOOKED      416
#define PROTO_TOO_LATE            417
#define PROTO_MEETING_NOT_STARTED 418
#define PROTO_TIME_IN_PAST        419
#define PROTO_INTERNAL_ERROR      500

#endif
