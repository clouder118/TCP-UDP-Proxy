#include "4module_d.h"

unsigned long long get_current_time_us() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (unsigned long long)tv.tv_sec * 1000000 + tv.tv_usec;
}

int main() {
    ModuleDContext ctx;

    // 初始化模块D
    if (module_d_init(&ctx) != 0) {
        fprintf(stderr, "Module D init failed\n");
        return -1;
    }

    // 模拟10次请求（测试核心功能）
    printf("\n=== Testing Module D ===\n");
    const char *client_ip = "192.168.0.1";
    const char *api_key = "test_api_key_123";

    for (int i = 0; i < 10; i++) {
        // 记录请求开始时间
        unsigned long long start_us = get_current_time_us();
        // 1. 安全检查
        int allow = module_d_security_check(&ctx, client_ip, api_key);
        if (!allow) {
            printf("Request %d: Denied\n", i+1);
            continue;
        }

        // 2. 模拟建立连接
        module_d_update_connection(&ctx, 1);
        printf("Request %d: Allowed (current connections: %d)\n",
               i+1, ctx.monitor_data.curr_connections);

        // 模拟HTTP/gRPC请求 + 记录流量（假设每个请求1KB数据）
        unsigned long long traffic_bytes = 1024;  // 1KB
        if (i% 2 == 0) {
            module_d_record_http_request(&ctx);
            module_d_record_traffic(&ctx, 1, traffic_bytes);  // 记录HTTP流量
        } else {
            module_d_record_grpc_request(&ctx);
            module_d_record_traffic(&ctx, 0, traffic_bytes);  // 记录gRPC流量
        }

        // 模拟数据包（每5个请求丢1个包）
        int is_lost = (i % 5 == 0) ? 1 : 0;
        module_d_record_packet(&ctx, is_lost);
        if (is_lost) {
            printf("Request %d: Packet lost\n", i);
        }

        // 3. 模拟请求结果（每3次模拟1次错误）
        int is_error = (i % 3 == 0) ? 1 : 0;
        module_d_record_request(&ctx, is_error);
        if (is_error) {
            printf("Request %d: Simulate error\n", i+1);
        }

        // 4. 模拟连接关闭
        module_d_update_connection(&ctx, -1);

        // 记录请求结束时间，计算延迟并上报
        unsigned long long end_us = get_current_time_us();
        unsigned long long latency_us = end_us - start_us;
        module_d_record_latency(&ctx, latency_us);

    }

    // 持续运行，观察监控与告警
    printf("\n=== Running, press Ctrl+C to exit ===\n");
    while (1) {
        sleep(3600);
    }

    // 销毁模块D（实际中由信号触发）
    module_d_destroy(&ctx);
    return 0;
}