#ifndef SERVER_DISPATCHER_H
#define SERVER_DISPATCHER_H

#include <cjson/cJSON.h>

#include "session.h"
#include "../common/protocol_json.h"

/*
 * Xử lý một request và trả về response JSON hoàn chỉnh.
 * Caller chịu trách nhiệm cJSON_Delete(response).
 */
cJSON *dispatcher_dispatch(
    Session *session,
    const ProtoRequest *request
);

/* Khóa dữ liệu dùng chung cho các handler nghiệp vụ */
void dispatcher_data_lock(void);
void dispatcher_data_unlock(void);

#endif