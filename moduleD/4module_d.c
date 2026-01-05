#include "4module_d.h"
#include <string.h>
#include <microhttpd.h>

// ==================== 日志模块（简化）====================
// 创建日志目录
static int create_log_dir() {
    struct stat st;
    if (stat(LOG_DIR, &st) == -1) {
        if (mkdir(LOG_DIR, 0755) == -1) {
            perror("mkdir log dir failed");
            return -1;
        }
    }
    return 0;
}

// 记录访问日志
static void log_access(const char *client_ip, const char *api_key, int is_allow) {
    char log_path[64];
    snprintf(log_path, sizeof(log_path), "%s/access.log", LOG_DIR);
    FILE *fp = fopen(log_path, "a+");
    if (!fp) return;

    time_t now = time(NULL);
    char time_str[32];
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", localtime(&now));

    fprintf(fp, "[%s] client_ip=%s api_key=%s status=%s\n",
            time_str, client_ip, api_key ? api_key : "NULL",
            is_allow ? "ALLOW" : "DENY");
    fclose(fp);
}

// 记录安全日志（告警+异常）
static void log_security(const char *level, const char *msg) {
    char log_path[64];
    snprintf(log_path, sizeof(log_path), "%s/security.log", LOG_DIR);
    FILE *fp = fopen(log_path, "a+");
    if (!fp) return;

    time_t now = time(NULL);
    char time_str[32];
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", localtime(&now));

    fprintf(fp, "[%s] [%s] %s\n", time_str, level, msg);
    fclose(fp);
}
// 读取日志文件内容
static int read_log_file(const char *log_filename, char *log_buf, int buf_len) {
    if (!log_filename || !log_buf || buf_len <= 0) {
        return -1;
    }

    char log_path[64];
    snprintf(log_path, sizeof(log_path), "%s/%s", LOG_DIR, log_filename);
    FILE *fp = fopen(log_path, "r");
    if (!fp) {
        snprintf(log_buf, buf_len, "日志文件不存在：%s", log_filename);
        return -1;
    }

    // 存储最近100行日志（环形缓冲区，只保留最新的100行）
    char *lines[100] = {0};
    int line_count = 0;
    char line_buf[1024];  // 单行日志最大长度（足够存储常规日志）

    // 逐行读取整个文件（保证字符完整，无乱码）
    while (fgets(line_buf, sizeof(line_buf), fp) != NULL) {
        // 去掉换行符（fgets会保留换行符）
        line_buf[strcspn(line_buf, "\n")] = '\0';
        
        // 用环形缓冲区存储：超过100行时，覆盖最旧的行
        if (line_count >= 100) {
            free(lines[0]);  // 释放最旧的行
            // 所有行向前移动一位
            for (int i = 0; i < 99; i++) {
                lines[i] = lines[i+1];
            }
            line_count = 99;
        }
        // 复制当前行到缓冲区
        lines[line_count] = strdup(line_buf);
        line_count++;
    }
    fclose(fp);

    // 倒序拼接（最新的日志在最前面）
    log_buf[0] = '\0';
    for (int i = line_count - 1; i >= 0; i--) {
        if (lines[i] == NULL) continue;
        // 拼接行内容，避免缓冲区溢出
        strncat(log_buf, lines[i], buf_len - strlen(log_buf) - 2);
        strncat(log_buf, "\n", buf_len - strlen(log_buf) - 1);
        free(lines[i]);  // 释放内存
        if (strlen(log_buf) >= buf_len - 1) {
            break;
        }
    }

    // 处理空日志的情况
    if (line_count == 0) {
        snprintf(log_buf, buf_len, "日志文件为空");
    }

    return 0;
}

// ==================== 监控模块（简化）====================
// 记录HTTP/gRPC流量（单位：字节）
void module_d_record_traffic(ModuleDContext *ctx, int is_http, unsigned long long bytes) {
    if (!ctx) return;
    pthread_mutex_lock(&ctx->monitor_data.lock);
    if (is_http) {
        ctx->monitor_data.total_http_traffic += bytes;
    } else {
        ctx->monitor_data.total_grpc_traffic += bytes;
    }
    pthread_mutex_unlock(&ctx->monitor_data.lock);
}

// 记录数据包（is_lost=1表示丢包）
void module_d_record_packet(ModuleDContext *ctx, int is_lost) {
    if (!ctx) return;
    pthread_mutex_lock(&ctx->monitor_data.lock);
    ctx->monitor_data.total_packets++;
    if (is_lost) {
        ctx->monitor_data.lost_packets++;
    }
    pthread_mutex_unlock(&ctx->monitor_data.lock);
}

// 记录HTTP请求（累加计数器）
void module_d_record_http_request(ModuleDContext *ctx) {
    if (!ctx) return;
    pthread_mutex_lock(&ctx->monitor_data.lock);
    ctx->monitor_data.total_http_requests++;
    pthread_mutex_unlock(&ctx->monitor_data.lock);
}

// 记录gRPC请求（累加计数器）
void module_d_record_grpc_request(ModuleDContext *ctx) {
    if (!ctx) return;
    pthread_mutex_lock(&ctx->monitor_data.lock);
    ctx->monitor_data.total_grpc_requests++;
    pthread_mutex_unlock(&ctx->monitor_data.lock);
}

// 记录请求延迟（单位：微秒，环形缓冲区存储）
void module_d_record_latency(ModuleDContext *ctx, unsigned long long latency_us) {
    if (!ctx) return;

    pthread_mutex_lock(&ctx->monitor_data.lock);
    // 环形缓冲区存储：覆盖旧数据（保持最近LATENCY_BUFFER_SIZE条记录）
    ctx->monitor_data.latency_buffer[ctx->monitor_data.latency_index] = latency_us;
    // 更新索引（环形循环）
    ctx->monitor_data.latency_index = (ctx->monitor_data.latency_index + 1) % LATENCY_BUFFER_SIZE;
    // 更新有效记录数（不超过缓冲区大小）
    if (ctx->monitor_data.latency_count < LATENCY_BUFFER_SIZE) {
        ctx->monitor_data.latency_count++;
    }
    pthread_mutex_unlock(&ctx->monitor_data.lock);
}

// 计算P50/P99分位数（排序后取对应位置值）
void calculate_latency_percentile(ModuleDContext *ctx) {
    if (!ctx || ctx->monitor_data.latency_count == 0) {
        // 无有效延迟记录时，置0
        pthread_mutex_lock(&ctx->monitor_data.lock);
        ctx->monitor_data.p50_latency = 0.0f;
        ctx->monitor_data.p99_latency = 0.0f;
        pthread_mutex_unlock(&ctx->monitor_data.lock);
        return;
    }

    pthread_mutex_lock(&ctx->monitor_data.lock);
    // 1. 拷贝有效延迟数据到临时数组
    unsigned long long temp_latency[LATENCY_BUFFER_SIZE];
    int valid_count = ctx->monitor_data.latency_count;
    for (int i = 0; i < valid_count; i++) {
        temp_latency[i] = ctx->monitor_data.latency_buffer[i];
    }
    pthread_mutex_unlock(&ctx->monitor_data.lock);

    // 2. 冒泡排序（简单高效，适用于1000条以内数据）
    for (int i = 0; i < valid_count - 1; i++) {
        for (int j = 0; j < valid_count - i - 1; j++) {
            if (temp_latency[j] > temp_latency[j+1]) {
                unsigned long long temp = temp_latency[j];
                temp_latency[j] = temp_latency[j+1];
                temp_latency[j+1] = temp;
            }
        }
    }

    // 3. 计算P50/P99对应索引
    int p50_index = (int)(valid_count * 0.5f);  // 50%位置
    int p99_index = (int)(valid_count * 0.95f); // 99%位置
    // 边界处理：索引不超过有效数据长度
    p50_index = p50_index >= valid_count ? valid_count - 1 : p50_index;
    p99_index = p99_index >= valid_count ? valid_count - 1 : p99_index;

    // 4. 转换为毫秒（1毫秒=1000微秒），存入监控数据
    pthread_mutex_lock(&ctx->monitor_data.lock);
    ctx->monitor_data.p50_latency = (float)temp_latency[p50_index] / 1000.0f;
    ctx->monitor_data.p99_latency = (float)temp_latency[p99_index] / 1000.0f;
    pthread_mutex_unlock(&ctx->monitor_data.lock);
}

// 采集CPU使用率（简化：读取/proc/stat）
static float collect_cpu_usage() {
    FILE *fp = fopen("/proc/stat", "r");
    if (!fp) return 0.0f;

    unsigned long long user, nice, sys, idle, iowait, irq, softirq;
    fscanf(fp, "cpu %llu %llu %llu %llu %llu %llu %llu",
           &user, &nice, &sys, &idle, &iowait, &irq, &softirq);
    fclose(fp);

    unsigned long long total = user + nice + sys + idle + iowait + irq + softirq;
    unsigned long long used = total - idle;
    return (float)used / total * 100;
}

// 采集内存使用率（简化：读取/proc/meminfo）
static float collect_mem_usage() {
    FILE *fp = fopen("/proc/meminfo", "r");
    if (!fp) {
        perror("fopen /proc/meminfo failed");
        return 0.0f;
    }

    // 初始化所有需要的字段，默认值0
    unsigned long total = 0, free = 0, buff = 0, cache = 0, sreclaimable = 0;
    char line[256];  // 存储每行数据

    // 按“字段名匹配”读取，不依赖字段顺序
    while (fgets(line, sizeof(line), fp) != NULL) {
        if (sscanf(line, "MemTotal: %lu", &total) == 1) {
            continue;
        } else if (sscanf(line, "MemFree: %lu", &free) == 1) {
            continue;
        } else if (sscanf(line, "Buffers: %lu", &buff) == 1) {
            continue;
        } else if (sscanf(line, "Cached: %lu", &cache) == 1) {
            continue;
        } else if (sscanf(line, "SReclaimable: %lu", &sreclaimable) == 1) {
            continue;
        }
    }
    fclose(fp);

    // 容错：若总内存为0，返回0.0f避免除零错误
    if (total == 0) {
        printf("[WARN] MemTotal is 0, maybe /proc/meminfo read failed\n");
        return 0.0f;
    }

    // Linux标准内存使用率计算逻辑：已用内存 = 总内存 - 空闲 - 缓冲区 - 缓存 - 可回收Slab
    unsigned long used = total - free - buff - cache - sreclaimable;
    // 容错：避免used为负（极端情况下，如缓存为0）
    if (used > total || used < 0) {
        used = total - free;  // 降级计算：仅减去空闲内存
    }

    // 计算使用率并返回
    float usage = (float)used / total * 100;
    return usage;
}
// 监控采集线程（每秒采集1次）
static void* monitor_collect_thread(void *arg) {
    ModuleDContext *ctx = (ModuleDContext*)arg;

    long long last_http_req = 0;
    long long last_grpc_req = 0;
    unsigned long long last_total_traffic = 0;  // 上一秒总流量

    while (ctx->running) {
        pthread_mutex_lock(&ctx->monitor_data.lock);

        // 采集资源指标
        ctx->monitor_data.cpu_usage = collect_cpu_usage();
        ctx->monitor_data.mem_usage = collect_mem_usage();

        // 计算连接数使用率
        ctx->monitor_data.conn_usage = (float)ctx->monitor_data.curr_connections / MAX_CONN_LIMIT * 100;

        // 计算错误率
        if (ctx->monitor_data.total_requests > 0) {
            ctx->monitor_data.error_rate = (float)ctx->monitor_data.error_requests / ctx->monitor_data.total_requests * 100;
        }
        // 计算HTTP/gRPC吞吐量（当前请求数 - 上一秒请求数）
        ctx->monitor_data.http_throughput = ctx->monitor_data.total_http_requests - last_http_req;
        ctx->monitor_data.grpc_throughput = ctx->monitor_data.total_grpc_requests - last_grpc_req;
        // 更新上一秒的请求数
        last_http_req = ctx->monitor_data.total_http_requests;
        last_grpc_req = ctx->monitor_data.total_grpc_requests;

        // 计算当前秒流量（转换为KB/s）
        unsigned long long current_total = ctx->monitor_data.total_http_traffic + ctx->monitor_data.total_grpc_traffic;
        ctx->monitor_data.current_traffic = (current_total - last_total_traffic) / 1024.0f;  // 字节转KB
        last_total_traffic = current_total;

        // 计算丢包率
        if (ctx->monitor_data.total_packets > 0) {
            ctx->monitor_data.packet_loss_rate = (float)ctx->monitor_data.lost_packets / ctx->monitor_data.total_packets * 100;
        } else {
            ctx->monitor_data.packet_loss_rate = 0.0f;
        }

        pthread_mutex_unlock(&ctx->monitor_data.lock);

        calculate_latency_percentile(ctx);

        sleep(1);  // 1秒采集1次
    }
    return NULL;
}

// ==================== 告警模块（简化）====================
// 阈值检查与告警（仅打印日志+文件记录）
static void* alert_check_thread(void *arg) {
    ModuleDContext *ctx = (ModuleDContext*)arg;
    while (ctx->running) {
        pthread_mutex_lock(&ctx->monitor_data.lock);

        // CPU告警
        if (ctx->monitor_data.cpu_usage > CPU_THRESHOLD) {
            char msg[128];
            snprintf(msg, sizeof(msg), "CPU使用率超限: %.1f%% (阈值: %.1f%%)",
                     ctx->monitor_data.cpu_usage, CPU_THRESHOLD);
            log_security("WARNING", msg);
            printf("[ALERT] %s\n", msg);
        }

        // 内存告警
        if (ctx->monitor_data.mem_usage > MEM_THRESHOLD) {
            char msg[128];
            snprintf(msg, sizeof(msg), "内存使用率超限: %.1f%% (阈值: %.1f%%)",
                     ctx->monitor_data.mem_usage, MEM_THRESHOLD);
            log_security("CRITICAL", msg);
            printf("[ALERT] %s\n", msg);
        }

        // 连接数告警
        if (ctx->monitor_data.conn_usage > CONN_THRESHOLD) {
            char msg[128];
            snprintf(msg, sizeof(msg), "连接数使用率超限: %.1f%% (当前连接数: %d)",
                     ctx->monitor_data.conn_usage, ctx->monitor_data.curr_connections);
            log_security("WARNING", msg);
            printf("[ALERT] %s\n", msg);
        }

        // 错误率告警
        if (ctx->monitor_data.error_rate > ERROR_THRESHOLD) {
            char msg[128];
            snprintf(msg, sizeof(msg), "服务错误率超限: %.1f%% (阈值: %.1f%%)",
                     ctx->monitor_data.error_rate, ERROR_THRESHOLD);
            log_security("WARNING", msg);
            printf("[ALERT] %s\n", msg);
        }

        pthread_mutex_unlock(&ctx->monitor_data.lock);
        sleep(5);  // 5秒检查1次告警
    }
    return NULL;
}

// ==================== 安全模块（简化）====================
// 检查IP是否在白名单
static int is_ip_allowed(SecurityConfig *cfg, const char *client_ip) {
    for (int i = 0; i < cfg->whitelist_count; i++) {
        if (strcmp(client_ip, cfg->ip_whitelist[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

// 检查单IP连接数是否超限
static int is_conn_limit_ok(ModuleDContext *ctx, const char *client_ip) {
    // 简化：不统计单个IP连接数，直接返回允许（实际可扩展为哈希表统计）
    (void)client_ip;
    pthread_mutex_lock(&ctx->monitor_data.lock);
    int ok = (ctx->monitor_data.curr_connections < ctx->sec_cfg.single_ip_conn_limit);
    pthread_mutex_unlock(&ctx->monitor_data.lock);
    return ok;
}
// 可视化模块
// 前端页面的HTML内容（包含日志查看模块）
static const char* get_dashboard_html() {
    return "<!DOCTYPE html>\n"
           "<html lang=\"zh-CN\">\n"
           "<head>\n"
           "    <meta charset=\"UTF-8\">\n"
           "    <title>高性能TCP-UDP代理服务器监控仪表盘</title>\n"
           "    <script src=\"https://cdn.bootcdn.net/ajax/libs/echarts/5.4.3/echarts.min.js\"></script>\n"
           "    <style>\n"
           "        .dashboard { display: grid; grid-template-columns: 1fr 1fr; grid-template-rows: 300px 300px; gap: 20px; padding: 20px; font-family: Arial, sans-serif; }\n"
           "        .panel { background: #f5f5f5; border-radius: 8px; padding: 15px; box-shadow: 0 2px 4px rgba(0,0,0,0.1); }\n"
           "        .panel h3 { margin: 0 0 15px 0; color: #333; }\n"
           "        .res-container { display: flex; justify-content: space-around; align-items: center; height: 100%; }\n"
           "        .card-container { display: flex; justify-content: space-around; align-items: center; height: 100%; flex-wrap: wrap; }\n"
           "        .card { text-align: center; margin: 0 20px; }\n"
           "        .card .value { font-size: 36px; font-weight: bold; margin: 10px 0; }\n"
           "        .card .label { color: #666; font-size: 14px; }\n"
           "        .error-rate { color: #e74c3c; }\n"
           "        .conn-count { color: #3498db; }\n"
           "        .latency-p50 { color: #2ecc71; }\n"
           "        .latency-p99 { color: #e67e22; }\n"
           "        .throughput-http { color: #9b59b6; }\n"
           "        .throughput-grpc { color: #1abc9c; }\n"
           "        .traffic { color: #f39c12; }\n"  // 流量颜色
           "        .packet-loss { color: #e74c3c; }\n"  // 丢包率颜色
           "        /* 日志按钮样式 */\n"
           "        #openLogModal {\n"
           "            display: block !important;\n"
           "            width: 200px;\n"
           "            height: 50px;\n"
           "            line-height: 50px;\n"
           "            text-align: center;\n"
           "            background: #3498db !important;\n"
           "            color: white !important;\n"
           "            font-size: 16px;\n"
           "            font-weight: bold;\n"
           "            border-radius: 8px;\n"
           "            margin: 40px auto 60px auto !important;\n"
           "            cursor: pointer;\n"
           "            border: none;\n"
           "        }\n"
           "        /* 日志弹窗样式 */\n"
           "        .log-modal { position: fixed; top: 0; left: 0; width: 100%; height: 100%; background: rgba(0,0,0,0.5); display: none; justify-content: center; align-items: center; z-index: 9999; }\n"
           "        .log-modal-content { width: 80%; height: 80%; background: #fff; border-radius: 8px; padding: 20px; box-sizing: border-box; display: flex; flex-direction: column; }\n"
           "        .log-modal-header { display: flex; justify-content: space-between; align-items: center; margin-bottom: 15px; border-bottom: 1px solid #eee; padding-bottom: 10px; }\n"
           "        .log-modal-title { font-size: 18px; font-weight: bold; color: #333; }\n"
           "        .log-close-btn { width: 30px; height: 30px; line-height: 30px; text-align: center; background: #e74c3c; color: #fff; border-radius: 50%; cursor: pointer; }\n"
           "        .log-type-switch { margin-bottom: 10px; }\n"
           "        .log-type-btn { padding: 6px 12px; margin-right: 10px; background: #f5f5f5; border: 1px solid #ddd; border-radius: 4px; cursor: pointer; }\n"
           "        .log-type-btn.active { background: #3498db; color: #fff; border-color: #3498db; }\n"
           "        .log-content { flex: 1; border: 1px solid #eee; border-radius: 4px; padding: 10px; overflow: auto; font-size: 12px; line-height: 1.5; color: #333; background: #f9f9f9; white-space: pre-wrap; }\n"
           "        .log-refresh-btn { padding: 6px 12px; background: #2ecc71; color: #fff; border: none; border-radius: 4px; cursor: pointer; margin-top: 10px; }\n"
           "    </style>\n"
           "</head>\n"
           "<body>\n"
           "    <h2 style=\"text-align: center; margin: 20px 0;\">高性能TCP-UDP代理服务器监控仪表盘</h2>\n"
           "    <div class=\"dashboard\">\n"
           "        <!-- 资源使用率面板 -->\n"
           "        <div class=\"panel\"><h3>资源使用率</h3>\n"
           "            <div class=\"res-container\">\n"
           "                <div id=\"cpu-chart\" style=\"width: 45%; height: 250px;\"></div>\n"
           "                <div id=\"mem-chart\" style=\"width: 45%; height: 250px;\"></div>\n"
           "            </div>\n"
           "        </div>\n"
           "        <!-- 先放请求统计面板（原吞吐量位置） -->\n"
           "        <div class=\"panel\"><h3>请求统计（近30秒）</h3><div id=\"request-chart\" style=\"width: 100%; height: 250px;\"></div></div>\n"
           "        <!-- 核心指标面板 -->\n"
           "        <div class=\"panel\"><h3>核心指标</h3><div class=\"card-container\">\n"
           "            <div class=\"card\"><div class=\"label\">当前连接数</div><div class=\"value conn-count\" id=\"conn-count\">0</div></div>\n"
           "            <div class=\"card\"><div class=\"label\">错误率</div><div class=\"value error-rate\" id=\"error-rate\">0.00%</div></div>\n"
           "            <div class=\"card\"><div class=\"label\">P50延迟(ms)</div><div class=\"value latency-p50\" id=\"p50-latency\">0.00</div></div>\n"
           "            <div class=\"card\"><div class=\"label\">P99延迟(ms)</div><div class=\"value latency-p99\" id=\"p99-latency\">0.00</div></div>\n"
           "        </div></div>\n"
           "        <!-- 后放吞吐量统计面板（原请求统计位置） -->\n"
           "        <div class=\"panel\"><h3>核心指标</h3>\n"
           "            <div class=\"card-container\">\n"
           "                <div class=\"card\"><div class=\"label\">HTTP吞吐量(QPS)</div><div class=\"value throughput-http\" id=\"http-throughput\">0.00</div></div>\n"
           "                <div class=\"card\"><div class=\"label\">gRPC吞吐量(TPS)</div><div class=\"value throughput-grpc\" id=\"grpc-throughput\">0.00</div></div>\n"
           "                <div class=\"card\"><div class=\"label\">当前流量(KB/s)</div><div class=\"value traffic\" id=\"current-traffic\">0.00</div></div>\n"  // 新增流量卡片
           "                <div class=\"card\"><div class=\"label\">丢包率(%)</div><div class=\"value packet-loss\" id=\"packet-loss-rate\">0.00</div></div>\n"  // 新增丢包率卡片
           "            </div>\n"
           "        </div>\n"
           "    </div>\n"
           "    <!-- 日志按钮 -->\n"
           "    <button id=\"openLogModal\">点击查看系统日志</button>\n"
           "\n"
           "    <!-- 日志弹窗 -->\n"
           "    <div class=\"log-modal\" id=\"logModal\">\n"
           "        <div class=\"log-modal-content\">\n"
           "            <div class=\"log-modal-header\">\n"
           "                <div class=\"log-modal-title\">系统日志查看</div>\n"
           "                <div class=\"log-close-btn\" id=\"closeLogModal\">×</div>\n"
           "            </div>\n"
           "            <div class=\"log-type-switch\">\n"
           "                <button class=\"log-type-btn active\" data-type=\"access\">访问日志（access.log）</button>\n"
           "                <button class=\"log-type-btn\" data-type=\"security\">安全日志（security.log）</button>\n"
           "            </div>\n"
           "            <div class=\"log-content\" id=\"logContent\">正在加载日志...</div>\n"
           "            <button class=\"log-refresh-btn\" id=\"refreshLog\">刷新日志</button>\n"
           "        </div>\n"
           "    </div>\n"
           "\n"
           "    <script>\n"
           "        // 初始化图表\n"
           "        const cpuChart = echarts.init(document.getElementById('cpu-chart'));\n"
           "        const memChart = echarts.init(document.getElementById('mem-chart'));\n"
           "        const requestChart = echarts.init(document.getElementById('request-chart'));\n"
           "        // 绑定DOM元素\n"
           "        const p50LatencyElem = document.getElementById('p50-latency');\n"
           "        const p99LatencyElem = document.getElementById('p99-latency');\n"
           "        const httpThroughputElem = document.getElementById('http-throughput');\n"
           "        const grpcThroughputElem = document.getElementById('grpc-throughput');\n"
           "        const currentTrafficElem = document.getElementById('current-traffic');\n"  // 新增流量元素
           "        const packetLossRateElem = document.getElementById('packet-loss-rate');\n"  // 新增丢包率元素
           "\n"
           "        // 仪表盘配置\n"
           "        const gaugeOption = { series: [{ type: 'gauge', startAngle: 90, endAngle: -270, pointer: { show: false }, progress: { show: true, overlap: false, roundCap: true, clip: false, itemStyle: { color: { type: 'linear', x: 0, y: 0, x2: 1, y2: 0, data: [[0, '#67e0e3'], [1, '#37a2da']] } } }, axisLine: { lineStyle: { width: 40 } }, splitLine: { show: false }, axisTick: { show: false }, axisLabel: { show: false }, title: { fontSize: 14, offsetCenter: [0, 20] }, detail: { width: 60, height: 14, fontSize: 14, color: '#000', borderColor: 'auto', formatter: '{value}%', offsetCenter: [0, 0] }, data: [{ value: 0, name: '使用率' }] }] };\n"
           "        cpuChart.setOption({ ...gaugeOption, series: [{ ...gaugeOption.series[0], data: [{ value: 0, name: 'CPU' }] }] });\n"
           "        memChart.setOption({ ...gaugeOption, series: [{ ...gaugeOption.series[0], data: [{ value: 0, name: '内存' }] }] });\n"
           "\n"
           "        // 请求统计图表配置\n"
           "        const requestOption = { tooltip: { trigger: 'axis' }, legend: { data: ['总请求数', '错误请求数'] }, grid: { left: '10%', right: '5%', bottom: '15%' }, xAxis: { type: 'time', splitNumber: 5, axisLabel: { formatter: '{mm}:{ss}' } }, yAxis: { type: 'value', min: 0 }, series: [{ name: '总请求数', type: 'line', smooth: true, data: [] }, { name: '错误请求数', type: 'line', smooth: true, data: [] }] };\n"
           "        requestChart.setOption(requestOption);\n"
           "        const requestData = { total: [], error: [] };\n"
           "\n"
           "        // 定时更新数据\n"
           "        setInterval(async () => {\n"
           "            try {\n"
           "                const response = await fetch('/metrics');\n"
           "                const data = await response.json();\n"
           "                // 更新CPU/内存图表\n"
           "                cpuChart.setOption({ series: [{ data: [{ value: data.cpu_usage, name: 'CPU' }] }] });\n"
           "                memChart.setOption({ series: [{ data: [{ value: data.mem_usage, name: '内存' }] }] });\n"
           "                // 更新核心指标\n"
           "                document.getElementById('conn-count').textContent = data.curr_connections;\n"
           "                document.getElementById('error-rate').textContent = `${data.error_rate.toFixed(2)}%`;\n"
           "                p50LatencyElem.textContent = data.p50_latency.toFixed(2);\n"
           "                p99LatencyElem.textContent = data.p99_latency.toFixed(2);\n"
           "                // 更新吞吐量\n"
           "                httpThroughputElem.textContent = data.http_throughput.toFixed(2);\n"
           "                grpcThroughputElem.textContent = data.grpc_throughput.toFixed(2);\n"
           "                // 新增：更新流量、丢包率\n"
           "                currentTrafficElem.textContent = data.current_traffic.toFixed(2);\n"
           "                packetLossRateElem.textContent = data.packet_loss_rate.toFixed(2);\n"
           "                // 更新请求统计图表\n"
           "                const timestamp = new Date(data.timestamp * 1000);\n"
           "                requestData.total.push([timestamp, data.total_requests]);\n"
           "                requestData.error.push([timestamp, data.error_requests]);\n"
           "                if (requestData.total.length > 30) { requestData.total.shift(); requestData.error.shift(); }\n"
           "                requestChart.setOption({ series: [{ name: '总请求数', data: requestData.total }, { name: '错误请求数', data: requestData.error }] });\n"
           "            } catch (error) { console.error('拉取监控数据失败：', error); }\n"
           "        }, 1000);\n"
           "\n"
           "        // 窗口 resize 时重绘图表\n"
           "        window.addEventListener('resize', () => {\n"
           "            cpuChart.resize();\n"
           "            memChart.resize();\n"
           "            requestChart.resize();\n"
           "        });\n"
           "\n"
           "        // 日志模块逻辑（原有代码）\n"
           "        const logModal = document.getElementById('logModal');\n"
           "        const openLogModalBtn = document.getElementById('openLogModal');\n"
           "        const closeLogModalBtn = document.getElementById('closeLogModal');\n"
           "        const logContent = document.getElementById('logContent');\n"
           "        const refreshLogBtn = document.getElementById('refreshLog');\n"
           "        const logTypeBtns = document.querySelectorAll('.log-type-btn');\n"
           "        let currentLogType = 'access';\n"
           "\n"
           "        openLogModalBtn.addEventListener('click', () => {\n"
           "            logModal.style.display = 'flex';\n"
           "            loadLogData(currentLogType);\n"
           "        });\n"
           "\n"
           "        closeLogModalBtn.addEventListener('click', () => {\n"
           "            logModal.style.display = 'none';\n"
           "        });\n"
           "\n"
           "        logModal.addEventListener('click', (e) => {\n"
           "            if (e.target === logModal) logModal.style.display = 'none';\n"
           "        });\n"
           "\n"
           "        logTypeBtns.forEach(btn => {\n"
           "            btn.addEventListener('click', () => {\n"
           "                logTypeBtns.forEach(b => b.classList.remove('active'));\n"
           "                btn.classList.add('active');\n"
           "                currentLogType = btn.dataset.type;\n"
           "                loadLogData(currentLogType);\n"
           "            });\n"
           "        });\n"
           "\n"
           "        refreshLogBtn.addEventListener('click', () => loadLogData(currentLogType));\n"
           "\n"
           "        async function loadLogData(logType) {\n"
           "            try {\n"
           "                logContent.textContent = `正在加载${logType === 'access' ? '访问' : '安全'}日志...`;\n"
           "                const url = logType === 'access' ? '/logs/access' : '/logs/security';\n"
           "                const noCacheUrl = `${url}?t=${new Date().getTime()}`;\n"
           "                const response = await fetch(noCacheUrl);\n"
           "                const logText = await response.text();\n"
           "                logContent.textContent = logText;\n"
           "                setTimeout(() => logContent.scrollTop = 0, 0);\n"
           "            } catch (error) {\n"
           "                logContent.textContent = `加载日志失败：${error.message}`;\n"
           "                setTimeout(() => logContent.scrollTop = 0, 0);\n"
           "            }\n"
           "        }\n"
           "    </script>\n"
           "</body>\n"
           "</html>";
}

// 序列化监控数据为JSON字符串（核心：将MonitorData转为前端可解析的格式）
static void serialize_monitor_data(ModuleDContext *ctx, char *json_buf, int buf_len) {
    if (!ctx || !json_buf || buf_len <= 0) return;

    pthread_mutex_lock(&ctx->monitor_data.lock);

    // 格式化JSON数据（包含所有已实现的监控指标）
    snprintf(json_buf, buf_len,
             "{"
             "\"cpu_usage\":%.2f,"
             "\"mem_usage\":%.2f,"
             "\"curr_connections\":%d,"
             "\"conn_usage\":%.2f,"
             "\"total_requests\":%d,"
             "\"error_requests\":%d,"
             "\"error_rate\":%.2f,"
             "\"p50_latency\":%.2f,"  // 对应float类型，使用%.2f格式符
             "\"p99_latency\":%.2f,"  // 对应float类型，使用%.2f格式符
             "\"http_throughput\":%.2f,"  // HTTP吞吐量
             "\"grpc_throughput\":%.2f,"  // gRPC吞吐量
             "\"current_traffic\":%.2f,"  // 当前流量（KB/s）
             "\"packet_loss_rate\":%.2f,"// 丢包率（%）
             "\"timestamp\":%lld"
             "}",
             ctx->monitor_data.cpu_usage,
             ctx->monitor_data.mem_usage,
             ctx->monitor_data.curr_connections,
             ctx->monitor_data.conn_usage,
             ctx->monitor_data.total_requests,
             ctx->monitor_data.error_requests,
             ctx->monitor_data.error_rate,
             ctx->monitor_data.p50_latency,
             ctx->monitor_data.p99_latency,
             ctx->monitor_data.http_throughput,
             ctx->monitor_data.grpc_throughput,
             ctx->monitor_data.current_traffic,  // 新增流量字段
             ctx->monitor_data.packet_loss_rate, // 新增丢包率字段
             (long long)time(NULL)
    );

    pthread_mutex_unlock(&ctx->monitor_data.lock);
}

// HTTP请求处理回调函数（前端请求时触发）
enum MHD_Result http_request_handler(
    void *cls,
    struct MHD_Connection *connection,
    const char *url,
    const char *method,
    const char *version,
    const char *upload_data,
    size_t *upload_data_size,
    void **con_cls
)  {
    ModuleDContext *ctx = (ModuleDContext*)cls;
    char json_buf[1024] = {0};
    char log_buf[4096] = {0};  // 日志缓冲区，存储读取到的日志内容

    // 1. 处理根路径/，返回前端页面
    if (strcmp(method, "GET") == 0 && strcmp(url, "/") == 0) {
        const char *html = get_dashboard_html();
        struct MHD_Response *response = MHD_create_response_from_buffer(
            strlen(html), (void*)html, MHD_RESPMEM_PERSISTENT
        );
        MHD_add_response_header(response, "Content-Type", "text/html");
        enum MHD_Result ret = MHD_queue_response(connection, MHD_HTTP_OK, response);
        MHD_destroy_response(response);
        return ret;
    }

    // 2. 处理/metrics接口，返回监控数据
    if (strcmp(method, "GET") == 0 && strcmp(url, "/metrics") == 0) {
        serialize_monitor_data(ctx, json_buf, sizeof(json_buf));
        struct MHD_Response *response = MHD_create_response_from_buffer(
            strlen(json_buf), (void*)json_buf, MHD_RESPMEM_PERSISTENT
        );
        MHD_add_response_header(response, "Content-Type", "application/json");
        MHD_add_response_header(response, "Access-Control-Allow-Origin", "*"); // 兼容其他场景
        enum MHD_Result ret = MHD_queue_response(connection, MHD_HTTP_OK, response);
        MHD_destroy_response(response);
        return ret;
    }

    // 3. 处理日志接口（直接用固定路径，无参数）
    if (strcmp(method, "GET") == 0) {
        if (strcmp(url, "/logs/access") == 0) {
            read_log_file("access.log", log_buf, sizeof(log_buf));
        } else if (strcmp(url, "/logs/security") == 0) {
            read_log_file("security.log", log_buf, sizeof(log_buf));
        } else {
            // 其他GET请求返回404
            const char *not_found = "404 Not Found";
            struct MHD_Response *response = MHD_create_response_from_buffer(
                strlen(not_found), (void*)not_found, MHD_RESPMEM_PERSISTENT
            );
            enum MHD_Result ret = MHD_queue_response(connection, MHD_HTTP_NOT_FOUND, response);
            MHD_destroy_response(response);
            return ret;
        }

        // 返回日志内容
        struct MHD_Response *resp = MHD_create_response_from_buffer(
        strlen(log_buf), (void*)log_buf, MHD_RESPMEM_PERSISTENT
        );
        MHD_add_response_header(resp, "Content-Type", "text/plain; charset=utf-8");
        // 强化缓存控制：彻底禁用浏览器/代理缓存
        MHD_add_response_header(resp, "Cache-Control", "no-cache, no-store, must-revalidate, max-age=0");
        MHD_add_response_header(resp, "Pragma", "no-cache");
        MHD_add_response_header(resp, "Expires", "0");
        enum MHD_Result ret = MHD_queue_response(connection, MHD_HTTP_OK, resp);
        MHD_destroy_response(resp);
        return ret;
    }

    // 4. 非GET请求返回404
    const char *not_found = "404 Not Found";
    struct MHD_Response *response = MHD_create_response_from_buffer(
        strlen(not_found), (void*)not_found, MHD_RESPMEM_PERSISTENT
    );
    enum MHD_Result ret = MHD_queue_response(connection, MHD_HTTP_NOT_FOUND, response);
    MHD_destroy_response(response);
    return ret;
}
// 启动HTTP服务器（端口默认8080）
int start_http_server(ModuleDContext *ctx, int port) {
    struct MHD_Daemon *daemon;

    // 创建HTTP守护进程（非阻塞模式，不影响原有监控线程）
    daemon = MHD_start_daemon(
        MHD_USE_INTERNAL_POLLING_THREAD,  // 使用内部轮询线程
        port,                            // 监听端口
        NULL, NULL,                      // 无认证回调
        http_request_handler,             // 请求处理回调
        ctx,                                // 传递给回调的上下文（监控数据）
        MHD_OPTION_THREAD_POOL_SIZE, 4,  
        MHD_OPTION_END
    );

    if (!daemon) {
        perror("start HTTP server failed");
        return -1;
    }

    printf("HTTP server started on port %d, access /metrics for data\n", port);
    return 0;
}

// ==================== 对外接口 ====================
int module_d_init(ModuleDContext *ctx) {
    if (!ctx) return -1;
    memset(ctx, 0, sizeof(ModuleDContext));
    ctx->running = 1;

    // 初始化监控数据锁
    pthread_mutex_init(&ctx->monitor_data.lock, NULL);

    // 初始化监控数据默认值
    ctx->monitor_data.cpu_usage = 0.0f;
    ctx->monitor_data.mem_usage = 0.0f;
    ctx->monitor_data.curr_connections = 0;
    ctx->monitor_data.conn_usage = 0.0f;
    ctx->monitor_data.total_requests = 0;
    ctx->monitor_data.error_requests = 0;
    ctx->monitor_data.error_rate = 0.0f;
    // 初始化HTTP/gRPC统计
    ctx->monitor_data.total_http_requests = 0;
    ctx->monitor_data.total_grpc_requests = 0;
    ctx->monitor_data.http_throughput = 0.0f;
    ctx->monitor_data.grpc_throughput = 0.0f;
    // 初始化延迟相关字段
    memset(ctx->monitor_data.latency_buffer, 0, sizeof(ctx->monitor_data.latency_buffer));
    ctx->monitor_data.latency_index = 0;
    ctx->monitor_data.latency_count = 0;
    ctx->monitor_data.p50_latency = 0.0f;
    ctx->monitor_data.p99_latency = 0.0f;
    // 流量字段初始化
    ctx->monitor_data.total_http_traffic = 0;
    ctx->monitor_data.total_grpc_traffic = 0;
    ctx->monitor_data.current_traffic = 0.0f;
    // 丢包率字段初始化
    ctx->monitor_data.total_packets = 0;
    ctx->monitor_data.lost_packets = 0;
    ctx->monitor_data.packet_loss_rate = 0.0f;
    // 初始化安全配置（默认值）
    ctx->sec_cfg.whitelist_count = 2;
    strcpy(ctx->sec_cfg.ip_whitelist[0], "127.0.0.1");
    strcpy(ctx->sec_cfg.ip_whitelist[1], "192.168.0.1");
    strcpy(ctx->sec_cfg.ip_whitelist[2], "192.168.80.130");
    strcpy(ctx->sec_cfg.ip_whitelist[3], "10.200.137.171");
    ctx->sec_cfg.global_qps_limit = 1000;
    ctx->sec_cfg.single_ip_conn_limit = 100;

    // 创建日志目录
    if (create_log_dir() != 0) {
        return -1;
    }

    // 启动监控采集线程
    if (pthread_create(&ctx->monitor_thread, NULL, monitor_collect_thread, ctx) != 0) {
        perror("create monitor thread failed");
        return -1;
    }

    // 启动告警检查线程
    if (pthread_create(&ctx->alert_thread, NULL, alert_check_thread, ctx) != 0) {
        perror("create alert thread failed");
        return -1;
    }

    if (start_http_server(ctx, MONITOR_HTTP_PORT) != 0) {
        perror("start HTTP server failed");
        printf("Warning: HTTP server start failed, core monitor still running\n");
    }

    printf("Module D initialized successfully\n");
    return 0;
}

void module_d_destroy(ModuleDContext *ctx) {
    if (!ctx) return;
    ctx->running = 0;

    // 等待线程退出
    pthread_join(ctx->monitor_thread, NULL);
    pthread_join(ctx->alert_thread, NULL);

    // 销毁锁
    pthread_mutex_destroy(&ctx->monitor_data.lock);
    printf("Module D destroyed\n");
}

int module_d_security_check(ModuleDContext *ctx, const char *client_ip, const char *api_key) {
    if (!ctx || !client_ip) return 0;

    // 1. IP白名单检查
    if (!is_ip_allowed(&ctx->sec_cfg, client_ip)) {
        log_access(client_ip, api_key, 0);
        log_security("INFO", "Unauthorized IP access");
        return 0;
    }

    // 2. 连接数限制检查
    if (!is_conn_limit_ok(ctx, client_ip)) {
        log_access(client_ip, api_key, 0);
        log_security("INFO", "Single IP connection limit exceeded");
        return 0;
    }

    // 3. 凭证检查（简化：仅检查非空）
    if (!api_key || strlen(api_key) == 0) {
        log_access(client_ip, api_key, 0);
        log_security("INFO", "Empty API key");
        return 0;
    }

    // 检查通过
    log_access(client_ip, api_key, 1);
    return 1;
}

void module_d_record_request(ModuleDContext *ctx, int is_error) {
    if (!ctx) return;
    pthread_mutex_lock(&ctx->monitor_data.lock);
    ctx->monitor_data.total_requests++;
    if (is_error) {
        ctx->monitor_data.error_requests++;
    }
    pthread_mutex_unlock(&ctx->monitor_data.lock);
}

void module_d_update_connection(ModuleDContext *ctx, int delta) {
    if (!ctx) return;
    pthread_mutex_lock(&ctx->monitor_data.lock);
    ctx->monitor_data.curr_connections += delta;
    // 防止连接数为负
    if (ctx->monitor_data.curr_connections < 0) {
        ctx->monitor_data.curr_connections = 0;
    }
    pthread_mutex_unlock(&ctx->monitor_data.lock);
}