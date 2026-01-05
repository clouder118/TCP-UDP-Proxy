#ifndef BUDDY_SYSTEM_H
#define BUDDY_SYSTEM_H

// 引入size_t依赖
#include <cstddef>

// 伙伴系统（大块内存分配，课设版）
class BuddySystem {
public:
    // 构造函数：初始化内存池+页大小
    BuddySystem(char* buf, size_t size, size_t page_size);
    
    // 分配大块内存
    void* allocate(size_t size);
    
    // 释放内存
    void deallocate(void* ptr, size_t size);

private:
    char* buf_;         // 内存池起始地址
    size_t size_;       // 内存池总大小
    size_t page_size_;  // 页大小（伙伴系统最小分配单位）
};

#endif // BUDDY_SYSTEM_H