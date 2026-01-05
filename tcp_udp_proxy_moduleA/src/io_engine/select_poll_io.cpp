#include "io_engine/select_poll_io.h"
#include "common/log.h"
#include <cerrno>
#include <cstring>
// 新增：close函数需要的头文件（如果之前没有）
#include <unistd.h>

int SelectPollIO::init() {
    FD_ZERO(&read_fds_);
    FD_ZERO(&write_fds_);
    LOG_INFO("Select/Poll engine init success");
    return 0;
}

int SelectPollIO::add_fd(int fd, EventType_ events, EventCallback callback) {
    if (fd < 0 || !callback) {
        LOG_ERROR("Invalid fd or callback");
        return -1;
    }

    if (fd >= FD_SETSIZE) {
        LOG_ERROR("Fd=%d exceed FD_SETSIZE", fd);
        return -1;
    }

    // 记录事件和回调
    fd_events_[fd] = events;
    callbacks_[fd] = std::move(callback);

    // 更新fd_set
    if (events & EVENT_READ) FD_SET(fd, &read_fds_);
    if (events & EVENT_WRITE) FD_SET(fd, &write_fds_);

    // 更新最大fd
    if (fd > max_fd_) max_fd_ = fd;

    LOG_INFO("Add fd=%d to select/poll success", fd);
    return 0;
}

int SelectPollIO::modify_fd(int fd, EventType_ events) {
    if (fd < 0 || fd_events_.find(fd) == fd_events_.end()) {
        LOG_ERROR("Fd=%d not found in select/poll", fd);
        return -1;
    }

    // 清空旧事件
    FD_CLR(fd, &read_fds_);
    FD_CLR(fd, &write_fds_);

    // 设置新事件
    fd_events_[fd] = events;
    if (events & EVENT_READ) FD_SET(fd, &read_fds_);
    if (events & EVENT_WRITE) FD_SET(fd, &write_fds_);

    return 0;
}

int SelectPollIO::remove_fd(int fd) {
    if (fd < 0 || fd_events_.find(fd) == fd_events_.end()) {
        LOG_ERROR("Fd=%d not found in select/poll", fd);
        return -1;
    }

    // 清空fd_set
    FD_CLR(fd, &read_fds_);
    FD_CLR(fd, &write_fds_);

    // 删除映射
    fd_events_.erase(fd);
    callbacks_.erase(fd);

    // 更新max_fd_
    if (fd == max_fd_) {
        max_fd_ = -1;
        for (auto& p : fd_events_) {
            if (p.first > max_fd_) max_fd_ = p.first;
        }
    }

    LOG_INFO("Remove fd=%d from select/poll success", fd);
    return 0;
}

int SelectPollIO::wait(int timeout_ms) {
    // 拷贝fd_set（select会修改原集合）
    fd_set read_fds = read_fds_;
    fd_set write_fds = write_fds_;

    struct timeval tv;
    if (timeout_ms >= 0) {
        tv.tv_sec = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;
    }

    // 调用select
    int n = select(max_fd_ + 1, &read_fds, &write_fds, nullptr, timeout_ms >= 0 ? &tv : nullptr);
    if (n < 0) {
        if (errno == EINTR) {
            LOG_INFO("Select interrupted by signal");
            return 0;
        }
        LOG_ERROR("Select failed: %s", strerror(errno));
        return -1;
    }

    // 处理就绪事件
    for (int fd = 0; fd <= max_fd_; ++fd) {
        if (!FD_ISSET(fd, &read_fds) && !FD_ISSET(fd, &write_fds)) continue;

        auto it = callbacks_.find(fd);
        if (it == callbacks_.end()) continue;

        // ========== 核心修复：枚举位运算报错 ==========
        uint32_t event_val = 0; // 先转为底层类型uint32_t
        if (FD_ISSET(fd, &read_fds)) event_val |= static_cast<uint32_t>(EVENT_READ);
        if (FD_ISSET(fd, &write_fds)) event_val |= static_cast<uint32_t>(EVENT_WRITE);
        EventType_ event = static_cast<EventType_>(event_val); // 转回枚举类型

        // 调用回调函数
        it->second(fd, event);
    }

    return n;
}

void SelectPollIO::destroy() {
    FD_ZERO(&read_fds_);
    FD_ZERO(&write_fds_);
    fd_events_.clear();
    callbacks_.clear();
    max_fd_ = -1;
    LOG_INFO("Select/Poll engine destroyed");
}