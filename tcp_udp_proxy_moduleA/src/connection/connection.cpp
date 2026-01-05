#include "connection/connection.h"
#include <chrono>

Connection::Connection(int fd, const struct sockaddr_in& client_addr) 
    : fd_(fd), client_addr_(client_addr), state_(CONN_STATE_ESTABLISHED) {
    update_active_time();
}

Connection::~Connection() {
    if (fd_ >= 0) {
        close(fd_);  // 现在能识别close()了
        fd_ = -1;
    }
}

void Connection::update_active_time() {
    last_active_time_ = std::chrono::steady_clock::now();
}

bool Connection::is_timeout(int timeout_sec) const {
    auto now = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::seconds>(now - last_active_time_);
    return duration.count() >= timeout_sec;
}

void Connection::set_state(ConnectionState state) {
    state_ = state;
}