#include "memory/memory_pool.h"
#include <cstdlib>
#include <cstring>

// 初始化内存池
int MemoryPool::Init(size_t total_size) {
    total_size_ = total_size;
    // 分配内存池缓冲区
    buf_ = static_cast<char*>(malloc(total_size));
    if (!buf_) {
        return -1;
    }
    memset(buf_, 0, total_size);

    // 初始化Slab（小对象）和Buddy（大块）
    slab_allocator_ = new SlabAllocator(buf_, SLAB_SMALL_OBJ_SIZE * 100); // 100个小对象
    buddy_system_ = new BuddySystem(buf_ + SLAB_SMALL_OBJ_SIZE * 100, total_size - SLAB_SMALL_OBJ_SIZE * 100, 4096); // 剩余给Buddy

    return 0;
}

// 统一分配接口
void* MemoryPool::Allocate(size_t size) {
    if (size <= SLAB_SMALL_OBJ_SIZE) {
        return slab_allocator_->allocate(size); // 小对象用Slab
    } else {
        return buddy_system_->allocate(size);  // 大块用Buddy
    }
}

// 统一释放接口
void MemoryPool::Deallocate(void* ptr, size_t size) {
    if (size <= SLAB_SMALL_OBJ_SIZE) {
        slab_allocator_->deallocate(ptr, size);
    } else {
        buddy_system_->deallocate(ptr, size);
    }
}

// 销毁内存池
void MemoryPool::Destroy() {
    delete slab_allocator_;
    delete buddy_system_;
    free(buf_);
    buf_ = nullptr;
}