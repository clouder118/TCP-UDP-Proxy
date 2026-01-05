#ifndef EPOLL_IO_H
#define EPOLL_IO_H

#include "io_engine.h"
#include <sys/epoll.h>
#include <unordered_map>
#include <vector>

class EpollIO : public IOEngine {
public:
    EpollIO() : epoll_fd_(-1), events_(1024) {}
    ~EpollIO() override = default;

    // 仅修复：EventType_ 而非 EventType
    int init() override;
    int add_fd(int fd, EventType_ events, EventCallback callback) override;
    int modify_fd(int fd, EventType_ events) override;
    int remove_fd(int fd) override;
    int wait(int timeout_ms = -1) override;
    void destroy() override;

private:
    int epoll_fd_;
    std::vector<epoll_event> events_;
    std::unordered_map<int, EventCallback> callbacks_;
};

#endif // EPOLL_IO_H