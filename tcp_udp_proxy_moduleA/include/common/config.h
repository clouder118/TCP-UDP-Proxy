#ifndef CONFIG_H
#define CONFIG_H

// 系统头文件（基础依赖）
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <cstdint>

// ========== 仅保留宏配置，删除所有枚举定义 ==========
// 网络配置
#define LISTEN_PORT 8080
#define LISTEN_BACKLOG 1024

// 连接配置
#define MAX_CONNECTIONS 10000  // 最大并发连接数
#define CONN_TIMEOUT 30        // 连接超时时间（秒）
#define MAX_CONN_PER_IP 100    // 单IP最大连接数

// 内存配置
#define MEM_POOL_SIZE 512 * 1024 * 1024  // 内存池总大小（512MB）
#define SLAB_SMALL_OBJ_SIZE 4096         // Slab小对象最大尺寸
#define BUDDY_PAGE_SIZE 8192             // 伙伴系统页大小

// I/O模型枚举（保留，无冲突）
typedef enum {
    IO_MODEL_SELECT_POLL,
    IO_MODEL_EPOLL,
    IO_MODEL_IO_URING
} IOModelType;

#endif // CONFIG_H