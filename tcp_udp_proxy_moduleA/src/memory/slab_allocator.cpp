#include "memory/slab_allocator.h"
// 引入malloc/free依赖
#include <cstdlib>
// 引入内存操作
#include <cstring>

// 构造函数
SlabAllocator::SlabAllocator(char* buf, size_t size) 
    : buf_(buf), size_(size), used_(0) {}

// 分配内存（小对象，简化实现）
void* SlabAllocator::allocate(size_t size) {
    // 简单内存池分配：剩余空间足够则分配，否则用malloc
    if (used_ + size <= size_) {
        char* ptr = buf_ + used_;
        used_ += size;
        // 内存清零（可选，课设优化）
        memset(ptr, 0, size);
        return ptr;
    }
    // 空间不足，调用系统malloc
    return malloc(size);
}

// 释放内存
void SlabAllocator::deallocate(void* ptr, size_t size) {
    (void)size; // 忽略参数（课设简化）
    // 若ptr在缓冲区范围内，标记为未使用（简化），否则调用free
    char* p = static_cast<char*>(ptr);
    if (p >= buf_ && p < buf_ + size_) {
        // 课设简化：仅清零，不做内存复用
        memset(ptr, 0, size);
    } else {
        free(ptr); // 系统分配的内存，调用free
    }
}