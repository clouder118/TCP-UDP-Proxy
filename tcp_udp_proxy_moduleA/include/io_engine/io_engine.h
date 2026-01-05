// include/io_engine/io_engine.h
#ifndef IO_ENGINE_H
#define IO_ENGINE_H

#include <cstdint>
#include <functional>

// IO模型枚举（核心，和main.cpp对齐）
enum IOModelType {
    IO_MODEL_UNKNOWN = 0,
    IO_MODEL_EPOLL = 1,
    IO_MODEL_SELECT_POLL = 2,
    IO_MODEL_IO_URING = 3
};

// 事件类型枚举（带底层类型，避免冲突）
typedef enum EventType_ : uint32_t {
    EVENT_READ = 1 << 0,
    EVENT_WRITE = 1 << 1
} EventType_;

// 事件回调函数类型
using EventCallback = std::function<void(int, EventType_)>;

// IO引擎基类
class IOEngine {
public:
    virtual ~IOEngine() = default;
    virtual int init() = 0;
    virtual int add_fd(int fd, EventType_ events, EventCallback callback) = 0;
    virtual int modify_fd(int fd, EventType_ events) = 0;
    virtual int remove_fd(int fd) = 0;
    virtual int wait(int timeout_ms = -1) = 0;
    virtual void destroy() = 0;
};

// 创建IO引擎实例（形参为IOModelType）
IOEngine* create_io_engine(IOModelType model);

#endif // IO_ENGINE_H