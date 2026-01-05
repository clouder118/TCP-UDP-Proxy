#ifndef SLAB_ALLOCATOR_H
#define SLAB_ALLOCATOR_H

// 引入size_t依赖
#include <cstddef>

// Slab小对象分配器（课设版）
class SlabAllocator {
public:
    // 构造函数：初始化内存缓冲区
    SlabAllocator(char* buf, size_t size);
    
    // 分配内存（小对象）
    void* allocate(size_t size);
    
    // 释放内存
    void deallocate(void* ptr, size_t size);

private:
    char* buf_;    // 内存缓冲区起始地址
    size_t size_;  // 缓冲区总大小
    size_t used_;  // 已使用大小
};

#endif // SLAB_ALLOCATOR_H