#pragma once
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PROTO_HTTP1,
    PROTO_TCP_RAW
} ProtocolType;

typedef struct {
    ProtocolType proto;   // 协议类型
    const void*  data;    // 原始数据
    size_t       len;
} Request;

#ifdef __cplusplus
}
#endif
