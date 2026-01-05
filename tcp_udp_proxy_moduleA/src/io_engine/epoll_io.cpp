#include "io_engine/epoll_io.h"
#include "common/log.h"
#include <cerrno>
#include <cstring>
#include <unistd.h>

int EpollIO::init() {
    epoll_fd_ = epoll_create1(EPOLL_CLOEXEC);
    if (epoll_fd_ < 0) {
        LOG_ERROR("Epoll create failed: %s", strerror(errno));
        return -1;
    }
    LOG_INFO("Epoll engine init success, epoll_fd=%d", epoll_fd_);
    return 0;
}

int EpollIO::add_fd(int fd, EventType_ events, EventCallback callback) {
    if (fd < 0 || !callback) {
        LOG_ERROR("Invalid fd or callback");
        return -1;
    }

    epoll_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.data.fd = fd;
    ev.events = 0;

    if (events & EVENT_READ) ev.events |= EPOLLIN;
    if (events & EVENT_WRITE) ev.events |= EPOLLOUT;
    // 【删除EPOLLET】：边缘触发改水平触发，保证大文件读写不中断
    // ev.events |= EPOLLET; 

    int ret = epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, fd, &ev);
    if (ret < 0) {
        LOG_ERROR("Epoll add fd=%d failed: %s", fd, strerror(errno));
        return -1;
    }

    callbacks_[fd] = std::move(callback);
    LOG_INFO("Add fd=%d to epoll success", fd);
    return 0;
}

int EpollIO::modify_fd(int fd, EventType_ events) {
    if (fd < 0 || callbacks_.find(fd) == callbacks_.end()) {
        LOG_ERROR("Fd=%d not found in epoll", fd);
        return -1;
    }

    epoll_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.data.fd = fd;
    ev.events = 0;

    if (events & EVENT_READ) ev.events |= EPOLLIN;
    if (events & EVENT_WRITE) ev.events |= EPOLLOUT;
    // 【删除EPOLLET】：同步修改为水平触发
    // ev.events |= EPOLLET;

    int ret = epoll_ctl(epoll_fd_, EPOLL_CTL_MOD, fd, &ev);
    if (ret < 0) {
        LOG_ERROR("Epoll modify fd=%d failed: %s", fd, strerror(errno));
        return -1;
    }
    return 0;
}

// 其余函数（remove_fd/wait/destroy）完全不变，此处省略（保持原有逻辑）

int EpollIO::remove_fd(int fd) {
    if (fd < 0 || callbacks_.find(fd) == callbacks_.end()) {
        LOG_ERROR("Fd=%d not found in epoll", fd);
        return -1;
    }

    int ret = epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, fd, nullptr);
    if (ret < 0) {
        LOG_ERROR("Epoll remove fd=%d failed: %s", fd, strerror(errno));
        return -1;
    }

    callbacks_.erase(fd);
    // 用LOG_INFO替换LOG_DEBUG
    LOG_INFO("Remove fd=%d from epoll success", fd);
    return 0;
}

int EpollIO::wait(int timeout_ms) {
    int n = epoll_wait(epoll_fd_, events_.data(), events_.size(), timeout_ms);
    if (n < 0) {
        if (errno == EINTR) {
            // 用LOG_INFO替换LOG_DEBUG
            LOG_INFO("Epoll wait interrupted by signal");
            return 0;
        }
        LOG_ERROR("Epoll wait failed: %s", strerror(errno));
        return -1;
    }

    // 处理就绪事件
    for (int i = 0; i < n; ++i) {
        int fd = events_[i].data.fd;
        auto it = callbacks_.find(fd);
        if (it == callbacks_.end()) {
            LOG_ERROR("Fd=%d callback not found", fd);
            continue;
        }

        // 修复：用EventType_而非EventType
        EventType_ event = static_cast<EventType_>(0);
        if (events_[i].events & EPOLLIN) event = static_cast<EventType_>(event | EVENT_READ);
        if (events_[i].events & EPOLLOUT) event = static_cast<EventType_>(event | EVENT_WRITE);
        
        // 调用回调函数
        it->second(fd, event);
    }

    // 扩容events_（保留，但忽略有符号/无符号警告）
    if (n == (int)events_.size()) {
        events_.resize(events_.size() * 2);
    }

    return n;
}

void EpollIO::destroy() {
    if (epoll_fd_ >= 0) {
        close(epoll_fd_);
        epoll_fd_ = -1;
    }
    callbacks_.clear();
    LOG_INFO("Epoll engine destroyed");
}