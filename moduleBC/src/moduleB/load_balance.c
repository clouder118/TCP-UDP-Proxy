#include "load_balance.h"
#include <stdlib.h>
#include <stdio.h>

LoadBalancer* lb_init(BackendPool* pool) {
    if (!pool) {
        fprintf(stderr, "BackendPool is NULL\n");
        return NULL;
    }

    LoadBalancer* lb = (LoadBalancer*)malloc(sizeof(LoadBalancer));
    if (!lb) {
        perror("malloc LoadBalancer failed");
        return NULL;
    }

    lb->pool = pool;
    atomic_init(&lb->round_robin_idx, 0);

    return lb;
}

BackendServer* lb_select_round_robin(LoadBalancer* lb) {
    if (!lb || !lb->pool) return NULL;

    BackendPool* pool = lb->pool;

    // 加互斥锁（替代读锁）
    pthread_mutex_lock(&pool->mutex);

    if (pool->active_count == 0) {
        pthread_mutex_unlock(&pool->mutex);
        fprintf(stderr, "no active backend server\n");
        return NULL;
    }

    uint32_t idx = atomic_fetch_add(&lb->round_robin_idx, 1) % pool->count;
    BackendServer* selected = NULL;

    for (int i = 0; i < pool->count; i++) {
        int current_idx = (idx + i) % pool->count;
        BackendServer* server = &pool->servers[current_idx];
        if (backend_server_is_available(server)) {
            selected = server;
            selected->conn_count++; // 直接更新连接数（已加锁）
            break;
        }
    }

    pthread_mutex_unlock(&pool->mutex); // 解锁

    if (selected) {
        printf("select backend server: %s:%d (conn_count: %d)\n", selected->ip, selected->port, selected->conn_count);
    }

    return selected;
}

void lb_destroy(LoadBalancer* lb) {
    if (lb) {
        free(lb);
    }
}
