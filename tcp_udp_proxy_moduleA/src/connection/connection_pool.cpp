#include "connection/connection_pool.h"
#include "common/utils.h"
#include <cstdio>
#include <unistd.h>

ConnectionPool::ConnectionPool() {
    // 初始化连接计数器（按IP分组）
    ip_conn_count_.clear();
    free_connections_.clear();
    used_connections_.clear();
}

ConnectionPool::~ConnectionPool() {
    // 关闭所有连接
    for (auto& conn : used_connections_) {
        close(conn.second->get_fd());
        delete conn.second;
    }
    for (auto& conn : free_connections_) {
        close(conn->get_fd());
        delete conn;
    }
}

// 获取空闲连接（连接复用）
Connection* ConnectionPool::get_free_connection() {
    if (free_connections_.empty()) return nullptr;

    auto conn = free_connections_.front();
    free_connections_.pop_front();
    conn->set_state(CONN_STATE_ESTABLISHED);
    conn->update_active_time();
    used_connections_[conn->get_fd()] = conn;
    return conn;
}

// 添加新连接（检查IP连接限制）
int ConnectionPool::add_new_connection(int fd, const struct sockaddr_in& client_addr) {
    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &client_addr.sin_addr, ip, INET_ADDRSTRLEN);

    // 检查单IP连接数限制
    if (ip_conn_count_[ip] >= MAX_CONN_PER_IP) {
        LOG_WARN("IP %s exceed max connections: %d", ip, MAX_CONN_PER_IP);
        return -1;
    }

    // 创建新连接对象
    auto conn = new Connection(fd, client_addr);
    used_connections_[fd] = conn;
    ip_conn_count_[ip]++;
    return 0;
}

// 释放连接到连接池（复用）
void ConnectionPool::release_connection(int fd) {
    auto it = used_connections_.find(fd);
    if (it == used_connections_.end()) return;

    auto conn = it->second;
    conn->set_state(CONN_STATE_INIT);
    conn->update_active_time();
    free_connections_.push_back(conn);
    used_connections_.erase(it);

    // 更新IP连接数
    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &conn->get_client_addr().sin_addr, ip, INET_ADDRSTRLEN);
    ip_conn_count_[ip]--;
}

// 清理超时僵尸连接
void ConnectionPool::clean_timeout_connections() {
    // 清理空闲连接中的超时连接
    auto free_it = free_connections_.begin();
    while (free_it != free_connections_.end()) {
        if ((*free_it)->is_timeout(CONN_TIMEOUT)) {
            int fd = (*free_it)->get_fd();
            LOG_INFO("Clean timeout free connection: fd=%d", fd);
            close(fd);
            delete *free_it;
            free_it = free_connections_.erase(free_it);
        } else {
            free_it++;
        }
    }

    // 清理使用中连接中的超时连接
    auto used_it = used_connections_.begin();
    while (used_it != used_connections_.end()) {
        if (used_it->second->is_timeout(CONN_TIMEOUT)) {
            int fd = used_it->first;
            LOG_INFO("Clean timeout used connection: fd=%d", fd);
            close(fd);
            delete used_it->second;
            used_it = used_connections_.erase(used_it);
        } else {
            used_it++;
        }
    }
}