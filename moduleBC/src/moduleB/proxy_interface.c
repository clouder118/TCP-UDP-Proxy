#include "proxy_interface.h"
#include "backend.h"
#include "load_balance.h"

#include <stdio.h>
#include <string.h>

static BackendPool* g_pool = NULL;
static LoadBalancer* g_lb = NULL;

int proxy_interface_init(int max_size) {
    if (g_pool && g_lb) return 0;

    g_pool = backend_pool_init(max_size);
    if (!g_pool) {
        fprintf(stderr, "[proxy_interface] backend_pool_init failed\n");
        return -1;
    }

    g_lb = lb_init(g_pool);
    if (!g_lb) {
        fprintf(stderr, "[proxy_interface] lb_init failed\n");
        backend_pool_destroy(g_pool);
        g_pool = NULL;
        return -2;
    }

    return 0;
}

int proxy_add_backend(const char* ip, uint16_t port) {
    if (!g_pool) return -1;
    return backend_pool_add_server(g_pool, ip, port);
}

int proxy_select_backend(BackendEndpoint* out) {
    if (!out) return -1;
    if (!g_lb) return -2;

    memset(out, 0, sizeof(BackendEndpoint));

    BackendServer* s = lb_select_round_robin(g_lb);
    if (!s) return -3;

    strncpy(out->ip, s->ip, sizeof(out->ip) - 1);
    out->port = s->port;
    out->status = (int)s->status;
    out->conn_count = s->conn_count;

    return 0;
}

/**
 * ✅ 新增：标记后端失败
 */
int proxy_mark_backend_failed(const char* ip, uint16_t port) {
    if (!g_pool) return -1;
    return backend_mark_server_failed(g_pool, ip, port);
}

void proxy_interface_destroy() {
    if (g_lb) {
        lb_destroy(g_lb);
        g_lb = NULL;
    }
    if (g_pool) {
        backend_pool_destroy(g_pool);
        g_pool = NULL;
    }
}
