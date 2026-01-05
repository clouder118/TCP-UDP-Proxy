#ifndef BACKEND_H
#define BACKEND_H

#include <stdint.h>
#include <stdbool.h>
#include <netinet/in.h>
#include <pthread.h> // 确认这行存在

// 枚举定义不变
typedef enum {
    BACKEND_STATUS_UP,
    BACKEND_STATUS_DOWN,
    BACKEND_STATUS_CHECKING
} BackendStatus;

// 单个后端服务器结构体不变
typedef struct {
    char ip[16];
    uint16_t port;
    int conn_count;
    BackendStatus status;
    struct sockaddr_in addr;
    int failed_times;
} BackendServer;

// 关键修改：pthread_rwlock_t → pthread_mutex_t
typedef struct {
    BackendServer* servers;
    int max_size;
    int count;
    int active_count;
    pthread_mutex_t mutex; // 互斥锁（替代读写锁，更简单）
} BackendPool;

// 函数声明不变
BackendPool* backend_pool_init(int max_size);
int backend_pool_add_server(BackendPool* pool, const char* ip, uint16_t port);
int backend_mark_server_failed(BackendPool* pool, const char* ip, uint16_t port);
bool backend_server_is_available(BackendServer* server);
void backend_pool_destroy(BackendPool* pool);

#endif // BACKEND_H
