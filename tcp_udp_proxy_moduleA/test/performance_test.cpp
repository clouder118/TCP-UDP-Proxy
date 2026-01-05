#include "common/log.h"
#include "common/config.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
#include <atomic>  // 新增：原子变量统计（多线程安全）
#include <chrono>  // 新增：计时

// 全局原子变量（多线程安全统计）
std::atomic<int> g_success_conn(0);
std::atomic<int> g_fail_conn(0);

void test_worker(int port, int conn_count) {
    for (int i = 0; i < conn_count; ++i) {
        int fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) {
            g_fail_conn++;  // 统计：socket创建失败
            continue;
        }

        struct sockaddr_in addr;
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

        if (connect(fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
            close(fd);
            g_fail_conn++;  // 统计：连接失败
            continue;
        }

        // 发送+接收数据
        char buf[1024] = "test data";
        ssize_t w_ret = write(fd, buf, sizeof(buf));
        ssize_t r_ret = read(fd, buf, sizeof(buf));
        
        // 统计：数据发送/接收成功才算连接成功
        if (w_ret > 0 && r_ret > 0) {
            g_success_conn++;
        } else {
            g_fail_conn++;
        }

        close(fd);
    }
}

int main(int argc, char* argv[]) {
    int port = LISTEN_PORT;
    int total_conn = 1000;
    int thread_count = 4;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--port") == 0 && i+1 < argc) {
            port = atoi(argv[i+1]);
        } else if (strcmp(argv[i], "--conn") == 0 && i+1 < argc) {
            total_conn = atoi(argv[i+1]);
        } else if (strcmp(argv[i], "--time") == 0 && i+1 < argc) {}
    }

    // 记录测试开始时间
    auto start_time = std::chrono::high_resolution_clock::now();
    LOG_INFO("Performance test start: port=%d, total_conn=%d, thread=%d", port, total_conn, thread_count);

    std::vector<std::thread> threads;
    int conn_per_thread = total_conn / thread_count;
    for (int i = 0; i < thread_count; ++i) {
        threads.emplace_back(test_worker, port, conn_per_thread);
    }

    for (auto& t : threads) {
        t.join();
    }

    // 计算耗时（毫秒）
    auto end_time = std::chrono::high_resolution_clock::now();
    auto cost_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time).count();

    // 输出详细统计结果（核心补充）
    LOG_INFO("Performance test finished");
    LOG_INFO("===== Test Result =====");
    LOG_INFO("Total conn: %d", total_conn);
    LOG_INFO("Success conn: %d", g_success_conn.load());
    LOG_INFO("Fail conn: %d", g_fail_conn.load());
    LOG_INFO("Total cost: %lld ms", cost_ms);
    LOG_INFO("Avg cost per conn: %.2f ms", (double)cost_ms / total_conn);

    return 0;
}