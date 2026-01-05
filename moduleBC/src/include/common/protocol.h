#ifndef PROTOCOL_H
#define PROTOCOL_H

#define PROTO_TCP_RAW 1

typedef struct {
    char* raw;
    int raw_len;
    int proto;
} Request;

#endif
