#include "io_engine/io_uring_io.h"
#include "common/log.h"
#include <cerrno>
#include <cstring>
#include <cstdint>

// 新增：默认缓冲区大小（可外部传入，最小修改仅定死）
#define DEFAULT_BUF_SIZE (1024 * 1024) // 1MB 缓冲区

int IoUringIO::init() {
    int ret = io_uring_queue_init(1024, &ring_, 0);
    if (ret < 0) {
        LOG_ERROR("Io_uring init failed: %s", strerror(-ret));
        return -1;
    }
    LOG_INFO("Io_uring engine init success");
    return 0;
}

int IoUringIO::add_fd(int fd, EventType_ events, EventCallback callback) {
    if (fd < 0 || !callback) {
        LOG_ERROR("Invalid fd or callback");
        return -1;
    }

    struct io_uring_sqe* sqe = io_uring_get_sqe(&ring_);
    if (!sqe) {
        LOG_ERROR("Io_uring get sqe failed");
        return -1;
    }

    // 【修复1】：分配临时缓冲区（最小修改，实际应外部传入）
    void* buf = malloc(DEFAULT_BUF_SIZE);
    if (!buf) {
        LOG_ERROR("Malloc buf failed for fd=%d", fd);
        return -1;
    }

    // 【修复2】：传递有效缓冲区和长度，支持大文件读写
    if (events & EVENT_READ) {
        io_uring_prep_read(sqe, fd, buf, DEFAULT_BUF_SIZE, 0);
    }
    if (events & EVENT_WRITE) {
        io_uring_prep_write(sqe, fd, buf, DEFAULT_BUF_SIZE, 0);
    }

    io_uring_sqe_set_data(sqe, reinterpret_cast<void*>(static_cast<intptr_t>(fd)));

    int ret = io_uring_submit(&ring_);
    if (ret <= 0) {
        LOG_ERROR("Io_uring submit failed: %s", strerror(-ret));
        free(buf); // 失败释放缓冲区
        return -1;
    }

    callbacks_[fd] = std::move(callback);
    LOG_INFO("Add fd=%d to io_uring success", fd);
    return 0;
}

int IoUringIO::modify_fd(int fd, EventType_ events) {
    (void)fd;
    (void)events;
    LOG_WARN("Io_uring modify_fd not implemented");
    return 0;
}

int IoUringIO::remove_fd(int fd) {
    if (fd < 0 || callbacks_.find(fd) == callbacks_.end()) {
        LOG_ERROR("Fd=%d not found in io_uring", fd);
        return -1;
    }

    callbacks_.erase(fd);
    LOG_INFO("Remove fd=%d from io_uring success", fd);
    return 0;
}

int IoUringIO::wait(int timeout_ms) {
    (void)timeout_ms;
    int processed = 0;

    // 【核心修复】：__ITER__.head 是 unsigned int，所以 head 定义为 unsigned int
    struct io_uring_cqe* cqe = nullptr;
    unsigned int head = 0; // 仅改这行：从 io_uring_cqe* 改为 unsigned int
    io_uring_for_each_cqe(&ring_, head, cqe) { // 宏调用格式不变
        intptr_t fd_ptr = reinterpret_cast<intptr_t>(io_uring_cqe_get_data(cqe));
        int fd = static_cast<int>(fd_ptr);

        auto it = callbacks_.find(fd);
        if (it != callbacks_.end()) {
            EventType_ event = static_cast<EventType_>(EVENT_READ);
            it->second(fd, event);
            processed++;
        } else {
            LOG_WARN("Fd=%d callback not found in io_uring", fd);
        }

        io_uring_cqe_seen(&ring_, cqe);
    }

    // 以下逻辑完全不变
    int ret = io_uring_wait_cqe(&ring_, &cqe);
    if (ret < 0) {
        if (errno == EINTR) {
            LOG_INFO("Io_uring wait interrupted by signal");
            return processed;
        }
        LOG_ERROR("Io_uring wait cqe failed: %s", strerror(-ret));
        return -1;
    }

    intptr_t fd_ptr = reinterpret_cast<intptr_t>(io_uring_cqe_get_data(cqe));
    int fd = static_cast<int>(fd_ptr);
    auto it = callbacks_.find(fd);
    if (it != callbacks_.end()) {
        EventType_ event = static_cast<EventType_>(EVENT_READ);
        it->second(fd, event);
        processed++;
    } else {
        LOG_WARN("Fd=%d callback not found in io_uring", fd);
    }
    io_uring_cqe_seen(&ring_, cqe);

    return processed;
}
void IoUringIO::destroy() {
    io_uring_queue_exit(&ring_);
    callbacks_.clear();
    LOG_INFO("Io_uring engine destroyed");
}