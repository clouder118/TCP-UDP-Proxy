#ifndef MODULE_D_H
#define MODULE_D_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <microhttpd.h> 

// 全局常量
#define MAX_IP_LEN 16
#define MAX_API_KEY_LEN 64
#define LOG_DIR "./logs"
#define MAX_CONN_LIMIT 10000  // 最大并发连接数
#define MONITOR_HTTP_PORT 8081  // 监控HTTP服务端口
// 延迟缓冲区大小（存储最近1000条请求延迟，可调整）
#define LATENCY_BUFFER_SIZE 1000
// 监控阈值配置（简化为宏定义）
#define CPU_THRESHOLD 80.0f    // CPU使用率阈值(%)
#define MEM_THRESHOLD 90.0f    // 内存使用率阈值(%)
#define CONN_THRESHOLD 80.0f   // 连接数使用率阈值(%)
#define ERROR_THRESHOLD 3.0f   // 服务错误率阈值(%)

// 安全配置（简化）
typedef struct {
    char ip_whitelist[10][MAX_IP_LEN];  // IP白名单
    int whitelist_count;
    int global_qps_limit;               // 全局限速(QPS)
    int single_ip_conn_limit;           // 单IP最大连接数
} SecurityConfig;

// 监控数据结构体（简化，仅保留核心指标）
typedef struct {
    // 网络指标
    int curr_connections;  // 当前并发连接数
    float conn_usage;      // 连接数使用率(%)
    // 资源指标
    float cpu_usage;       // CPU使用率(%)
    float mem_usage;       // 内存使用率(%)
    // 服务指标
    int total_requests;    // 总请求数
    int error_requests;    // 错误请求数
    float error_rate;      // 错误率(%)
    // HTTP/gRPC请求统计
    long long total_http_requests;  // HTTP总请求数
    long long total_grpc_requests;  // gRPC总请求数
    float http_throughput;          // HTTP吞吐量（QPS）
    float grpc_throughput;          // gRPC吞吐量（TPS）
    // 流量统计（单位：字节）
    unsigned long long total_http_traffic;  // HTTP总流量（字节）
    unsigned long long total_grpc_traffic;  // gRPC总流量（字节）
    float current_traffic;                  // 当前秒流量（KB/s）
    // 丢包率统计
    long long total_packets;    // 总数据包数
    long long lost_packets;     // 丢失数据包数
    float packet_loss_rate;     // 丢包率（%）
    // 延迟监测相关字段
    unsigned long long latency_buffer[LATENCY_BUFFER_SIZE];  // 延迟缓冲区（单位：微秒）
    int latency_index;     // 环形缓冲区当前索引
    int latency_count;     // 有效延迟记录数
    float p50_latency;     // P50延迟（毫秒，前端展示更友好）
    float p99_latency;     // P99延迟（毫秒，前端展示更友好）
    pthread_mutex_t lock;  // 线程安全锁
} MonitorData;

// 全局上下文（整合配置与数据）
typedef struct {
    SecurityConfig sec_cfg;
    MonitorData monitor_data;
    pthread_t monitor_thread;
    pthread_t alert_thread;
    int running;           // 运行标志
    struct MHD_Daemon *http_daemon;
} ModuleDContext;

// 函数声明
// 初始化模块D
int module_d_init(ModuleDContext *ctx);
// 销毁模块D
void module_d_destroy(ModuleDContext *ctx);
// 安全检查（IP白名单+速率限制）
int module_d_security_check(ModuleDContext *ctx, const char *client_ip, const char *api_key);
// 记录请求结果（用于统计错误率）
void module_d_record_request(ModuleDContext *ctx, int is_error);
// 记录连接变化（增加/减少）
void module_d_update_connection(ModuleDContext *ctx, int delta);
// 新增：记录请求延迟（单位：微秒）
void module_d_record_latency(ModuleDContext *ctx, unsigned long long latency_us);
// 新增：计算P50/P99分位数
void calculate_latency_percentile(ModuleDContext *ctx);

int start_http_server(ModuleDContext *ctx, int port);

void module_d_record_http_request(ModuleDContext *ctx);

void module_d_record_grpc_request(ModuleDContext *ctx);

void module_d_record_traffic(ModuleDContext *ctx, int is_http, unsigned long long bytes);

void module_d_record_packet(ModuleDContext *ctx, int is_lost);

enum MHD_Result http_request_handler(void *cls, struct MHD_Connection *conn, const char *url, const char *method, const char *version, const char *upload_data, size_t *upload_data_size, void **con_cls);

#endif // MODULE_D_H