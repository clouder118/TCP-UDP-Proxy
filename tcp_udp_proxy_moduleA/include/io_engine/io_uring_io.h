#ifndef IO_URING_IO_H
#define IO_URING_IO_H

#include "io_engine.h"
#include <liburing.h>
#include <unordered_map>

class IoUringIO : public IOEngine {
public:
    IoUringIO() : ring_{} {}
    ~IoUringIO() override = default;

    int init() override;
    int add_fd(int fd, EventType_ events, EventCallback callback) override;
    int modify_fd(int fd, EventType_ events) override;
    int remove_fd(int fd) override;
    int wait(int timeout_ms = -1) override;
    void destroy() override;

private:
    struct io_uring ring_;
    std::unordered_map<int, EventCallback> callbacks_;
};

#endif // IO_URING_IO_H