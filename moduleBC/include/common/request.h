#ifndef REQUEST_H
#define REQUEST_H

typedef struct {
    char* raw;
    int raw_len;
    int proto;   // 协议类型，如 HTTP1, HTTP2, GRPC, etc.
} Request;

#endif
