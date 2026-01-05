#ifndef MONITOR_BRIDGE_H
#define MONITOR_BRIDGE_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MonitorContext MonitorContext;

int monitor_init(int port, int max_connections);
void monitor_destroy();
void monitor_record_request(bool is_error);
void monitor_update_connection(int delta);
void monitor_record_latency(uint64_t latency_us);
void monitor_record_http_request();
void monitor_record_grpc_request();
void monitor_record_traffic(bool is_http, uint64_t bytes);
void monitor_record_packet(bool is_lost);
int monitor_get_current_connections();
float monitor_get_cpu_usage();
float monitor_get_mem_usage();
float monitor_get_error_rate();
float monitor_get_p50_latency();
float monitor_get_p99_latency();
int monitor_start_http_server(int port);
int monitor_security_check(const char *client_ip, const char *api_key);
bool monitor_is_running();

#ifdef __cplusplus
}
#endif

#endif
