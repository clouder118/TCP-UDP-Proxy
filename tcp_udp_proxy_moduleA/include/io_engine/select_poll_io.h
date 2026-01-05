#ifndef SELECT_POLL_IO_H
#define SELECT_POLL_IO_H

#include "io_engine.h"
#include <sys/select.h>
#include <unordered_map>

class SelectPollIO : public IOEngine {
public:
    SelectPollIO() : max_fd_(-1) {}
    ~SelectPollIO() override = default;

    int init() override;
    int add_fd(int fd, EventType_ events, EventCallback callback) override;
    int modify_fd(int fd, EventType_ events) override;
    int remove_fd(int fd) override;
    int wait(int timeout_ms = -1) override;
    void destroy() override;

private:
    int max_fd_;
    fd_set read_fds_;
    fd_set write_fds_;
    std::unordered_map<int, EventCallback> callbacks_;
    std::unordered_map<int, EventType_> fd_events_;
};

#endif // SELECT_POLL_IO_H