#ifndef PROTOCOL_JSON_H
#define PROTOCOL_JSON_H

#include <cjson/cJSON.h>

/*
 * Thông tin request sau khi parse và validate.
 *
 * type và data trỏ vào root JSON.
 * Vì vậy root phải còn tồn tại trong suốt thời gian sử dụng request.
 */
typedef struct {
    const char *type;
    int req_id;
    cJSON *data;
} ProtoRequest;

/*
 * Parse JSON và kiểm tra request envelope.
 *
 * Thành công:
 *   - Trả về 0.
 *   - *root_out chứa JSON root.
 *   - req_out chứa thông tin request.
 *
 * Thất bại:
 *   - Trả về -1.
 *   - *root_out = NULL.
 *
 * Người gọi phải cJSON_Delete(root_out) sau khi sử dụng xong.
 */
int proto_parse_request(
    const char *json,
    cJSON **root_out,
    ProtoRequest *req_out
);

/*
 * Tạo response envelope.
 *
 * data có thể là NULL, khi đó response sử dụng {}.
 * Hàm tạo bản sao của data nên không chiếm quyền sở hữu data gốc.
 *
 * Người gọi phải cJSON_Delete() kết quả.
 */
cJSON *proto_create_response(
    const char *type,
    int req_id,
    int code,
    const cJSON *data
);

/* Tạo response lỗi với data.msg bằng tiếng Anh. */
cJSON *proto_create_error(
    const char *type,
    int req_id,
    int code,
    const char *message
);

/* Chuyển JSON object thành chuỗi JSON không có format thừa. */
char *proto_serialize(const cJSON *json);

#endif