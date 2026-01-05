// 仅保留必要头文件
#define _POSIX_C_SOURCE 200112L
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include "io_engine/io_engine.h"
#include "common/log.h"
#include "memory/memory_pool.h"
#include "monitor/monitor_bridge.h"
#include "../../moduleBC/src/moduleC/moduleC.h"
#include "../../moduleBC/src/moduleB/proxy_interface.h"
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <pthread.h>
#include <cerrno>
#include <string>
#include <chrono>

// 全局变量
IOEngine* g_io_engine = nullptr;
IOModelType g_selected_model = IO_MODEL_UNKNOWN;

const int BACKEND_START_PORT = 9001;
const int BACKEND_COUNT = 5;

// 仅保留必要的模型名称映射（极简版）
std::string get_io_model_name(IOModelType model) {
    switch (model) {
        case IO_MODEL_EPOLL:
            return "epoll";
        case IO_MODEL_SELECT_POLL:
            return "select_poll";
        case IO_MODEL_IO_URING:
            return "io_uring";
        default:
            return "unknown";
    }
}

// 读事件回调（保持你原本的逻辑）
void on_read(int fd, EventType_ event) {
    (void)event;
    char buf[4096] = {0};
    auto start_time = std::chrono::high_resolution_clock::now();
    
    ssize_t n = read(fd, buf, sizeof(buf));
    if (n > 0) {
        moduleC_handle_request(fd, buf, (int)n);
        LOG_INFO("Client fd=%d recv: %ld bytes, forwarded by moduleC", fd, n);
        monitor_record_http_request();
        monitor_record_traffic(true, n);
        monitor_record_request(false);
    } else if (n == 0) {
        LOG_INFO("Client fd=%d disconnected", fd);
        monitor_update_connection(-1);
        close(fd);
    } else {
        LOG_ERROR("Read from fd=%d failed: %s", fd, strerror(errno));
        monitor_record_request(true);
        close(fd);
    }
    
    auto end_time = std::chrono::high_resolution_clock::now();
    auto latency_us = std::chrono::duration_cast<std::chrono::microseconds>(
        end_time - start_time).count();
    monitor_record_latency(latency_us);
}

// 接受连接回调（保持你原本的逻辑）
void on_accept(int listen_fd, EventType_ event) {
    (void)event;
    struct sockaddr_in client_addr;
    socklen_t len = sizeof(client_addr);
    int client_fd = accept(listen_fd, (struct sockaddr*)&client_addr, &len);
    if (client_fd < 0) {
        LOG_ERROR("Accept failed: %s", strerror(errno));
        return;
    }

    // 1. 提取客户端IP
    char client_ip[INET_ADDRSTRLEN] = {0};
    inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, sizeof(client_ip));
    LOG_INFO("New client connected, fd=%d, ip=%s", client_fd, client_ip);

    // 2. 调用桥接层的安全检查（核心！触发日志写入）
    const char* test_api_key = "test_valid_key_123"; // 测试用非空APIKey
    int is_allowed = monitor_security_check(client_ip, test_api_key);
    
    // 3. 根据检查结果处理连接
    if (!is_allowed) {
        LOG_WARN("Client %s (fd=%d) denied by security check", client_ip, client_fd);
        monitor_record_request(true);  // 记录错误请求
        monitor_update_connection(-1); // 连接数回退
        close(client_fd);
        return;
    }
    LOG_INFO("Client %s (fd=%d) passed security check", client_ip, client_fd);

    // 原有逻辑：更新连接数、添加IO事件
    monitor_update_connection(1);
    if (!g_io_engine) {
        LOG_ERROR("Global IO engine is null");
        monitor_record_request(true);
        close(client_fd);
        return;
    }
    int ret = g_io_engine->add_fd(client_fd, EVENT_READ, on_read);
    if (ret != 0) {
        LOG_ERROR("Add client fd=%d to %s engine failed", client_fd, get_io_model_name(g_selected_model).c_str());
        monitor_record_request(true);
        monitor_update_connection(-1);
        close(client_fd);
    }
}

// 清理线程（保持原样）
void* connection_cleaner_thread(void* arg) {
    (void)arg;
    while (true) {
        sleep(10);
    }
    return nullptr;
}

int main() {
    // 仅修改这里切换模型（极简）
    g_selected_model = IO_MODEL_IO_URING; //IO_MODEL_EPOLL ; IO_MODEL_SELECT_POLL ; IO_MODEL_IO_URING
  
    // 初始化日志（你原本的逻辑）
    Log::init();

    // 初始化内存池（你原本的逻辑）
    MemoryPool* pool = MemoryPool::GetInstance();
    if (pool->Init() != 0) {
        LOG_FATAL("Memory pool init failed");
        return -1;
    }
    LOG_INFO("Memory pool init success");

    // 创建socket（你原本的逻辑）
    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) {
        LOG_FATAL("Create socket failed: %s", strerror(errno));
        return -1;
    }
    LOG_INFO("Create socket success, listen_fd=%d", listen_fd);

    // 新增：设置非阻塞（避免accept阻塞）
    int flags = fcntl(listen_fd, F_GETFL, 0);
    fcntl(listen_fd, F_SETFL, flags | O_NONBLOCK);

    // 新增：端口复用（避免TIME_WAIT占用）
    int opt = 1;
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt));

    // 绑定+监听（你原本的逻辑）
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET; 
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(listen_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        LOG_FATAL("Bind port 8080 failed: %s", strerror(errno));
        close(listen_fd);
        return -1;
    }
    LOG_INFO("Bind port 8080 success");

    if (listen(listen_fd, 2048) < 0) {
        LOG_FATAL("Listen failed: %s", strerror(errno));
        close(listen_fd);
        return -1;
    }
    LOG_INFO("Listen on port 8080 success");

    // 创建IO引擎（仅修复类型匹配）
    g_io_engine = create_io_engine(g_selected_model);
    if (!g_io_engine) {
        LOG_FATAL("Create %s engine failed", get_io_model_name(g_selected_model).c_str());
        close(listen_fd);
        return -1;
    }

    if (g_io_engine->init() != 0) {
        LOG_FATAL("%s engine init failed", get_io_model_name(g_selected_model).c_str());
        delete g_io_engine;
        close(listen_fd);
        return -1;
    }
    LOG_INFO("%s engine init success", get_io_model_name(g_selected_model).c_str());

    // 添加监听fd
    int ret = g_io_engine->add_fd(listen_fd, EVENT_READ, on_accept);
    if (ret != 0) {
        LOG_FATAL("Add listen_fd=%d to %s engine failed", listen_fd, get_io_model_name(g_selected_model).c_str());
        g_io_engine->destroy();
        delete g_io_engine;
        close(listen_fd);
        return -1;
    }

    // 启动线程
    pthread_t tid;
    pthread_create(&tid, nullptr, connection_cleaner_thread, nullptr);

    // 初始化监控模块
    if (monitor_init(8081, 10000) != 0) {
        LOG_ERROR("Monitor module init failed, continuing without monitoring");
    } else {
        LOG_INFO("Monitor module init success");
        LOG_INFO("Monitor dashboard available at http://localhost:8081");
    }

    // 初始化模块B（后端池 + LB）
    proxy_interface_init(32);
    for (int i = 0; i < BACKEND_COUNT; i++) {
        proxy_add_backend("127.0.0.1", BACKEND_START_PORT + i);
    }

    // 动态日志（核心修复：不再写死）
    LOG_INFO("Proxy server start (%s mode), port: 8080", get_io_model_name(g_selected_model).c_str());

    // 事件循环
    while (true) {
        g_io_engine->wait(1000);
    }

    // 销毁监控模块
    monitor_destroy();

    // 销毁资源
    g_io_engine->destroy();
    delete g_io_engine;
    pool->Destroy();
    close(listen_fd);
    return 0;
}