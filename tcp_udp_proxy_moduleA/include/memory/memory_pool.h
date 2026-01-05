#ifndef MEMORY_POOL_H
#define MEMORY_POOL_H

// 必须引入子模块头文件（解决类未识别）
#include "slab_allocator.h"
#include "buddy_system.h"
// 引入基础依赖
#include <cstddef>

// 内存池配置
#define SLAB_SMALL_OBJ_SIZE 4096  // 小对象阈值

// 内存池总控类（整合Slab+Buddy）
class MemoryPool {
public:
    // 单例模式（课设简化）
    static MemoryPool* GetInstance() {
        static MemoryPool instance;
        return &instance;
    }

    // 初始化内存池
    int Init(size_t total_size = 1024 * 1024 * 10); // 10MB默认

    // 统一分配接口
    void* Allocate(size_t size);

    // 统一释放接口
    void Deallocate(void* ptr, size_t size);

    // 销毁内存池
    void Destroy();

private:
    // 私有构造/析构（单例）
    MemoryPool() : slab_allocator_(nullptr), buddy_system_(nullptr), buf_(nullptr) {}
    ~MemoryPool() = default;

    // 禁止拷贝
    MemoryPool(const MemoryPool&) = delete;
    MemoryPool& operator=(const MemoryPool&) = delete;

    SlabAllocator* slab_allocator_;  // 小对象分配器
    BuddySystem* buddy_system_;      // 大块内存分配器
    char* buf_;                      // 内存池缓冲区
    size_t total_size_;              // 总大小
};

#endif // MEMORY_POOL_H