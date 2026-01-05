#include "moduleC.h"
#include "../moduleB/proxy_interface.h"

#include <iostream>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

static int connect_backend(const char* backend_ip, int backend_port) {
    int backend_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (backend_fd < 0) {
        perror("socket backend_fd");
        return -1;
    }

    sockaddr_in backend_addr{};
    backend_addr.sin_family = AF_INET;
    backend_addr.sin_port = htons(backend_port);

    if (inet_pton(AF_INET, backend_ip, &backend_addr.sin_addr) != 1) {
        perror("inet_pton backend_ip");
        close(backend_fd);
        return -2;
    }

    if (connect(backend_fd, (sockaddr*)&backend_addr, sizeof(backend_addr)) < 0) {
        // 这里不 perror，让外层处理打印
        close(backend_fd);
        return -3;
    }

    return backend_fd;
}

static int forward_once(int client_fd, const char* data, int len,
                        const char* backend_ip, int backend_port) {
    int backend_fd = connect_backend(backend_ip, backend_port);
    if (backend_fd < 0) return backend_fd;

    // 1) send request to backend
    ssize_t sent = send(backend_fd, data, len, 0);
    if (sent <= 0) {
        perror("send backend");
        close(backend_fd);
        return -4;
    }

    // 2) recv response (simple: single recv)
    char buf[4096];
    ssize_t n = recv(backend_fd, buf, sizeof(buf), 0);
    if (n <= 0) {
        perror("recv backend");
        close(backend_fd);
        return -5;
    }

    // 3) write response back to client_fd
    ssize_t w = write(client_fd, buf, n);
    if (w <= 0) {
        perror("write client");
        close(backend_fd);
        return -6;
    }

    close(backend_fd);
    return 0;
}

void moduleC_handle_request(int client_fd, const char* data, int len) {
    if (!data || len <= 0) {
        std::cerr << "[ModuleC] invalid input\n";
        return;
    }

    // init only once
    static bool initialized = false;
    if (!initialized) {
        if (proxy_interface_init(32) != 0) {
            std::cerr << "[ModuleC] proxy_interface_init failed\n";
            return;
        }

        // TODO: from config
        proxy_add_backend("127.0.0.1", 9001);
        proxy_add_backend("127.0.0.1", 9002);

        initialized = true;
    }

    // ✅ failover retry
    const int max_retry = 8;
    for (int attempt = 0; attempt < max_retry; attempt++) {
        BackendEndpoint ep;
        if (proxy_select_backend(&ep) != 0) {
            std::cerr << "[ModuleC] no backend available\n";
            return;
        }

        std::cout << "[ModuleC] attempt " << attempt + 1
                  << " selected backend " << ep.ip << ":" << ep.port
                  << " conn=" << ep.conn_count << std::endl;

        int ret = forward_once(client_fd, data, len, ep.ip, ep.port);
        if (ret == 0) {
            // success
            return;
        }

        // 连接失败：标记失败 + retry
        if (ret == -3) {
            std::cerr << "[ModuleC] connect failed " << ep.ip << ":" << ep.port
                      << " -> mark failed and retry\n";

            proxy_mark_backend_failed(ep.ip, ep.port);
            continue;
        }

        // 其他错误：直接返回
        std::cerr << "[ModuleC] forward_once failed ret=" << ret << std::endl;
        return;
    }

    std::cerr << "[ModuleC] all backends failed after retries\n";
}
