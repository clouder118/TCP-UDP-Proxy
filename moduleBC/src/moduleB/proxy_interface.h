#ifndef PROXY_INTERFACE_H
#define PROXY_INTERFACE_H

#include "common/request.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char ip[16];
    uint16_t port;
    int status;
    int conn_count;
} BackendEndpoint;

int proxy_interface_init(int max_size);
int proxy_add_backend(const char* ip, uint16_t port);
int proxy_select_backend(BackendEndpoint* out);

/**
 * ✅ 新增：标记某个后端失败（会累积 failed_times 并可能置为 DOWN）
 */
int proxy_mark_backend_failed(const char* ip, uint16_t port);

void proxy_interface_destroy();

#ifdef __cplusplus
}
#endif

#endif // PROXY_INTERFACE_H
