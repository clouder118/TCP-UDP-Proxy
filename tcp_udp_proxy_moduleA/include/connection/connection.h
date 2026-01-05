#ifndef CONNECTION_H
#define CONNECTION_H

// 新增：引入close()依赖的头文件
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <chrono>
#include <common/config.h>

// ========== 补全ConnectionState枚举（移回专属头文件） ==========
typedef enum {
    CONN_STATE_INIT,
    CONN_STATE_ESTABLISHED,
    CONN_STATE_CLOSING,
    CONN_STATE_CLOSED
} ConnectionState;

// 连接对象
class Connection {
public:
    Connection(int fd, const struct sockaddr_in& client_addr);
    ~Connection();

    int get_fd() const { return fd_; }
    ConnectionState get_state() const { return state_; }
    const struct sockaddr_in& get_client_addr() const { return client_addr_; }

    // 更新最后活动时间（用于僵尸连接检测）
    void update_active_time();
    // 检查是否超时
    bool is_timeout(int timeout_sec) const;

    // 状态转换
    void set_state(ConnectionState state);

private:
    int fd_;                          // 连接FD
    struct sockaddr_in client_addr_;  // 客户端地址
    ConnectionState state_;           // 连接状态
    std::chrono::steady_clock::time_point last_active_time_;  // 最后活动时间
};

#endif // CONNECTION_H