#ifndef LOAD_BALANCE_H
#define LOAD_BALANCE_H

#include "backend.h"
#include <stdatomic.h>  // 原子变量头文件（C11标准）

// ==================== 结构体定义：负载均衡器 ====================
typedef struct {
    BackendPool* pool;          // 关联的后端服务器池
    atomic_uint round_robin_idx;// 轮询索引（原子变量：并发安全递增）
} LoadBalancer;

// ==================== 函数声明：负载均衡器操作 ====================
/**
 * @brief 初始化负载均衡器
 * @param pool 后端服务器池指针
 * @return 成功返回LoadBalancer指针，失败返回NULL
 */
LoadBalancer* lb_init(BackendPool* pool);

/**
 * @brief 轮询算法选择后端服务器
 * @param lb 负载均衡器指针
 * @return 成功返回选中的BackendServer指针，失败返回NULL
 */
BackendServer* lb_select_round_robin(LoadBalancer* lb);

/**
 * @brief 销毁负载均衡器
 * @param lb 负载均衡器指针
 */
void lb_destroy(LoadBalancer* lb);

#endif // LOAD_BALANCE_H
