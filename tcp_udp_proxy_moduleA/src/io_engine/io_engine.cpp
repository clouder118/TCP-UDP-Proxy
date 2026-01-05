#include "io_engine/io_engine.h"
#include "io_engine/epoll_io.h"
#include "io_engine/select_poll_io.h"
// #include "io_engine/io_uring_io.h"  

IOEngine* create_io_engine(IOModelType type) {
    switch (type) {
        case IO_MODEL_EPOLL:
            return new EpollIO();
        case IO_MODEL_SELECT_POLL:
            // return new SelectPollIO();  // 暂不实现，返回epoll兜底
            return new EpollIO();
        case IO_MODEL_IO_URING:
            // return new IoUringIO();  // 暂不实现，返回epoll兜底
            return new EpollIO();
        default:
            return new EpollIO();
    }
}