#include "memory/buddy_system.h"
// 引入malloc/free依赖
#include <cstdlib>
// 引入内存操作
#include <cstring>

// 构造函数
BuddySystem::BuddySystem(char* buf, size_t size, size_t page_size) 
    : buf_(buf), size_(size), page_size_(page_size) {}

// 分配大块内存（简化实现）
void* BuddySystem::allocate(size_t size) {
    // 计算需要的页数（向上取整）
    size_t pages = (size + page_size_ - 1) / page_size_;
    size_t alloc_size = pages * page_size_;
    
    // 内存池空间足够则分配，否则用malloc
    if (alloc_size <= size_) {
        char* ptr = buf_; // 课设简化：直接从起始地址分配
        memset(ptr, 0, alloc_size);
        return ptr;
    }
    return malloc(alloc_size);
}

// 释放内存
void BuddySystem::deallocate(void* ptr, size_t size) {
    (void)size; // 忽略参数（课设简化）
    char* p = static_cast<char*>(ptr);
    // 若在内存池范围内，清零；否则调用free
    if (p >= buf_ && p < buf_ + size_) {
        memset(ptr, 0, size);
    } else {
        free(ptr);
    }
}