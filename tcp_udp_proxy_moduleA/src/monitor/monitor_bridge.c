#include "monitor_bridge.h"
#include "4module_d.h"
#include <stdlib.h>
#include <string.h>

static ModuleDContext* g_monitor_ctx = NULL;
static bool g_monitor_initialized = false;

int monitor_init(int port, int max_connections) {
    if (g_monitor_initialized) {
        return 0;
    }

    g_monitor_ctx = (ModuleDContext*)malloc(sizeof(ModuleDContext));
    if (!g_monitor_ctx) {
        return -1;
    }

    memset(g_monitor_ctx, 0, sizeof(ModuleDContext));

    if (module_d_init(g_monitor_ctx) != 0) {
        free(g_monitor_ctx);
        g_monitor_ctx = NULL;
        return -1;
    }

    g_monitor_initialized = true;
    return 0;
}

int monitor_security_check(const char *client_ip, const char *api_key) {
    // 检查监控上下文是否初始化
    if (!g_monitor_ctx || !g_monitor_initialized) {
        return 0; // 未初始化则直接拒绝
    }
    // 调用核心的安全检查函数（触发日志写入）
    return module_d_security_check(g_monitor_ctx, client_ip, api_key);
}

void monitor_destroy() {
    if (g_monitor_ctx && g_monitor_initialized) {
        module_d_destroy(g_monitor_ctx);
        free(g_monitor_ctx);
        g_monitor_ctx = NULL;
        g_monitor_initialized = false;
    }
}

void monitor_record_request(bool is_error) {
    if (g_monitor_ctx && g_monitor_initialized) {
        module_d_record_request(g_monitor_ctx, is_error ? 1 : 0);
    }
}

void monitor_update_connection(int delta) {
    if (g_monitor_ctx && g_monitor_initialized) {
        module_d_update_connection(g_monitor_ctx, delta);
    }
}

void monitor_record_latency(uint64_t latency_us) {
    if (g_monitor_ctx && g_monitor_initialized) {
        module_d_record_latency(g_monitor_ctx, latency_us);
    }
}

void monitor_record_http_request() {
    if (g_monitor_ctx && g_monitor_initialized) {
        module_d_record_http_request(g_monitor_ctx);
    }
}

void monitor_record_grpc_request() {
    if (g_monitor_ctx && g_monitor_initialized) {
        module_d_record_grpc_request(g_monitor_ctx);
    }
}

void monitor_record_traffic(bool is_http, uint64_t bytes) {
    if (g_monitor_ctx && g_monitor_initialized) {
        module_d_record_traffic(g_monitor_ctx, is_http ? 1 : 0, bytes);
    }
}

void monitor_record_packet(bool is_lost) {
    if (g_monitor_ctx && g_monitor_initialized) {
        module_d_record_packet(g_monitor_ctx, is_lost ? 1 : 0);
    }
}

int monitor_get_current_connections() {
    if (g_monitor_ctx && g_monitor_initialized) {
        return g_monitor_ctx->monitor_data.curr_connections;
    }
    return 0;
}

float monitor_get_cpu_usage() {
    if (g_monitor_ctx && g_monitor_initialized) {
        return g_monitor_ctx->monitor_data.cpu_usage;
    }
    return 0.0f;
}

float monitor_get_mem_usage() {
    if (g_monitor_ctx && g_monitor_initialized) {
        return g_monitor_ctx->monitor_data.mem_usage;
    }
    return 0.0f;
}

float monitor_get_error_rate() {
    if (g_monitor_ctx && g_monitor_initialized) {
        return g_monitor_ctx->monitor_data.error_rate;
    }
    return 0.0f;
}

float monitor_get_p50_latency() {
    if (g_monitor_ctx && g_monitor_initialized) {
        return g_monitor_ctx->monitor_data.p50_latency;
    }
    return 0.0f;
}

float monitor_get_p99_latency() {
    if (g_monitor_ctx && g_monitor_initialized) {
        return g_monitor_ctx->monitor_data.p99_latency;
    }
    return 0.0f;
}

int monitor_start_http_server(int port) {
    if (g_monitor_ctx && g_monitor_initialized) {
        return start_http_server(g_monitor_ctx, port);
    }
    return -1;
}

bool monitor_is_running() {
    return g_monitor_initialized && g_monitor_ctx != NULL;
}
