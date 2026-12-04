#include "protocol_json.h"

#include <string.h>

int proto_parse_request(
    const char *json,
    cJSON **root_out,
    ProtoRequest *req_out
)
{
    if (json == NULL || root_out == NULL || req_out == NULL) {
        return -1;
    }

    *root_out = NULL;
    memset(req_out, 0, sizeof(*req_out));

    cJSON *root = cJSON_Parse(json);

    if (root == NULL || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return -1;
    }

    cJSON *type = cJSON_GetObjectItemCaseSensitive(root, "type");
    cJSON *req_id = cJSON_GetObjectItemCaseSensitive(root, "req_id");
    cJSON *data = cJSON_GetObjectItemCaseSensitive(root, "data");

    /* type phải là chuỗi không rỗng. */
    if (!cJSON_IsString(type) ||
        type->valuestring == NULL ||
        type->valuestring[0] == '\0') {
        cJSON_Delete(root);
        return -1;
    }

    /*
     * req_id phải là số nguyên dương trong phạm vi int.
     * Không chấp nhận số thực như 1.5 hoặc giá trị quá lớn.
     */
    if (!cJSON_IsNumber(req_id) ||
        req_id->valuedouble < 1 ||
        req_id->valuedouble > 2147483647 ||
        req_id->valuedouble != (double)(int)req_id->valuedouble) {
        cJSON_Delete(root);
        return -1;
    }

    /* data luôn phải là JSON object, kể cả khi không có tham số. */
    if (!cJSON_IsObject(data)) {
        cJSON_Delete(root);
        return -1;
    }

    req_out->type = type->valuestring;
    req_out->req_id = (int)req_id->valuedouble;
    req_out->data = data;

    *root_out = root;

    return 0;
}

cJSON *proto_create_response(
    const char *type,
    int req_id,
    int code,
    const cJSON *data
)
{
    if (type == NULL || type[0] == '\0' || req_id < 1) {
        return NULL;
    }

    cJSON *response = cJSON_CreateObject();
    if (response == NULL) {
        return NULL;
    }

    cJSON *response_data = NULL;

    if (data != NULL) {
        if (!cJSON_IsObject(data)) {
            cJSON_Delete(response);
            return NULL;
        }

        response_data = cJSON_Duplicate(data, 1);
    } else {
        response_data = cJSON_CreateObject();
    }

    if (response_data == NULL ||
        !cJSON_AddStringToObject(response, "type", type) ||
        !cJSON_AddNumberToObject(response, "req_id", req_id) ||
        !cJSON_AddNumberToObject(response, "code", code) ||
        !cJSON_AddItemToObject(response, "data", response_data)) {

        /*
         * Nếu response_data chưa được gắn vào response,
         * cần giải phóng riêng.
         */
        if (response_data != NULL &&
            cJSON_GetObjectItemCaseSensitive(response, "data") == NULL) {
            cJSON_Delete(response_data);
        }

        cJSON_Delete(response);
        return NULL;
    }

    return response;
}

cJSON *proto_create_error(
    const char *type,
    int req_id,
    int code,
    const char *message
)
{
    if (message == NULL) {
        return NULL;
    }

    cJSON *data = cJSON_CreateObject();
    if (data == NULL) {
        return NULL;
    }

    if (!cJSON_AddStringToObject(data, "msg", message)) {
        cJSON_Delete(data);
        return NULL;
    }

    cJSON *response = proto_create_response(
        type,
        req_id,
        code,
        data
    );

    cJSON_Delete(data);

    return response;
}

char *proto_serialize(const cJSON *json)
{
    if (json == NULL) {
        return NULL;
    }

    return cJSON_PrintUnformatted(json);
}