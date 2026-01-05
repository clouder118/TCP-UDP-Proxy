#ifndef CONNECTION_POOL_H
#define CONNECTION_POOL_H

// 新增：引入必要头文件
#include "connection.h"
#include <unordered_map>
#include <unordered_set>
#include <list>
#include <common/config.h>
#include <common/log.h>

class ConnectionPool {
public:
    ConnectionPool();
    ~ConnectionPool();

    // 获取空闲连接
    Connection* get_free_connection();

    // 添加新连接
    int add_new_connection(int fd, const struct sockaddr_in& client_addr);

    // 释放连接到池
    void release_connection(int fd);

    // 清理超时连接
    void clean_timeout_connections();

    // 获取使用中连接数（main.cpp中使用）
    size_t get_used_conn_count() const { return used_connections_.size(); }

    // 获取指定FD的使用中连接
    Connection* get_used_connection(int fd) {
        auto it = used_connections_.find(fd);
        return it != used_connections_.end() ? it->second : nullptr;
    }

private:
    // IP->连接数映射
    std::unordered_map<std::string, int> ip_conn_count_;
    // 空闲连接池
    std::list<Connection*> free_connections_;
    // 使用中连接（FD->Connection）
    std::unordered_map<int, Connection*> used_connections_;
};

#endif // CONNECTION_POOL_H