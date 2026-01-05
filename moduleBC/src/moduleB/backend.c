#include "backend.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>

// 1. 初始化后端池：pthread_rwlock_init → pthread_mutex_init
BackendPool* backend_pool_init(int max_size) {
    if (max_size <= 0) {
        fprintf(stderr, "backend_pool_init: max_size must be positive\n");
        return NULL;
    }

    BackendPool* pool = (BackendPool*)malloc(sizeof(BackendPool));
    if (!pool) {
        perror("malloc BackendPool failed");
        return NULL;
    }

    pool->servers = (BackendServer*)calloc(max_size, sizeof(BackendServer));
    if (!pool->servers) {
        perror("calloc BackendServer array failed");
        free(pool);
        return NULL;
    }

    pool->max_size = max_size;
    pool->count = 0;
    pool->active_count = 0;

    // 关键修改：初始化互斥锁
    if (pthread_mutex_init(&pool->mutex, NULL) != 0) {
        perror("pthread_mutex_init failed");
        free(pool->servers);
        free(pool);
        return NULL;
    }

    return pool;
}

// 2. 添加服务器：pthread_rwlock_wrlock → pthread_mutex_lock
int backend_pool_add_server(BackendPool* pool, const char* ip, uint16_t port) {
    if (!pool || !ip || port <= 0 || port > 65535) {
        fprintf(stderr, "invalid parameter\n");
        return -1;
    }

    // 加互斥锁（替代写锁）
    pthread_mutex_lock(&pool->mutex);

    if (pool->count >= pool->max_size) {
        fprintf(stderr, "backend pool is full\n");
        pthread_mutex_unlock(&pool->mutex); // 解锁
        return -1;
    }

    BackendServer* server = &pool->servers[pool->count];
    strncpy(server->ip, ip, sizeof(server->ip) - 1);
    server->ip[sizeof(server->ip) - 1] = '\0';
    server->port = port;
    server->conn_count = 0;
    server->status = BACKEND_STATUS_UP;
    server->failed_times = 0;

    memset(&server->addr, 0, sizeof(server->addr));
    server->addr.sin_family = AF_INET;
    server->addr.sin_port = htons(port);
    if (inet_pton(AF_INET, ip, &server->addr.sin_addr) != 1) {
        perror("inet_pton failed");
        pthread_mutex_unlock(&pool->mutex); // 解锁
        return -1;
    }

    pool->count++;
    pool->active_count++;

    pthread_mutex_unlock(&pool->mutex); // 解锁

    printf("add backend server success: %s:%d\n", ip, port);
    return 0;
}

// 3. 标记失败：添加互斥锁保护
int backend_mark_server_failed(BackendPool* pool, const char* ip, uint16_t port) {
    if (!pool || !ip) return -1;

    pthread_mutex_lock(&pool->mutex); // 加锁

    for (int i = 0; i < pool->count; i++) {
        BackendServer* server = &pool->servers[i];
        if (strcmp(server->ip, ip) == 0 && server->port == port) {
            server->failed_times++;
            if (server->failed_times >= 3 && server->status == BACKEND_STATUS_UP) {
                server->status = BACKEND_STATUS_DOWN;
                pool->active_count--;
                printf("server %s:%d marked as DOWN (failed %d times)\n", ip, port, server->failed_times);
            }
            pthread_mutex_unlock(&pool->mutex); // 解锁
            return 0;
        }
    }

    pthread_mutex_unlock(&pool->mutex); // 解锁
    fprintf(stderr, "server %s:%d not found\n", ip, port);
    return -1;
}

// 4. 检查可用状态：不变
bool backend_server_is_available(BackendServer* server) {
    return server && (server->status == BACKEND_STATUS_UP);
}

// 5. 销毁后端池：pthread_rwlock_destroy → pthread_mutex_destroy
void backend_pool_destroy(BackendPool* pool) {
    if (!pool) return;

    pthread_mutex_destroy(&pool->mutex); // 销毁互斥锁
    free(pool->servers);
    free(pool);
}
