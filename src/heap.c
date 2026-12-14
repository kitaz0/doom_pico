#include "board.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
// Only the Doom engine uses this heap; SDK allocations retain the internal heap.
// Doom runs on core 0. Core 1 only scans out video and never accesses this allocator.
typedef union Block Block;
union Block {
    struct {
        size_t size;
        Block* next;
        int available;
    } info;
    DoomHeapAlignment alignment;
};
static Block* first;
static size_t allocated, peak;
static uintptr_t heap_begin, heap_end;
void doom_heap_init(void* base, size_t bytes) {
    allocated = peak = 0;
    heap_begin = (uintptr_t)base;
    heap_end = heap_begin + bytes;
    first = base;
    first->info.size = bytes - sizeof(Block);
    first->info.next = NULL;
    first->info.available = 1;
}
void* doom_malloc(size_t bytes) {
    const size_t alignment = _Alignof(DoomHeapAlignment);
    if (!first || bytes > SIZE_MAX - alignment)
        return NULL;
    if (!bytes)
        bytes = 1;
    bytes = (bytes + alignment - 1) & ~(alignment - 1);
    for (Block* b = first; b; b = b->info.next) {
        if (!b->info.available || b->info.size < bytes)
            continue;
        if (b->info.size >= bytes + sizeof(Block) + alignment) {
            Block* tail = (Block*)((uint8_t*)(b + 1) + bytes);
            tail->info.size = b->info.size - bytes - sizeof(Block);
            tail->info.next = b->info.next;
            tail->info.available = 1;
            b->info.next = tail;
            b->info.size = bytes;
        }
        b->info.available = 0;
        allocated += b->info.size;
        if (allocated > peak)
            peak = allocated;
        return b + 1;
    }
    return NULL;
}
void doom_free(void* ptr) {
    if (!ptr)
        return;
    // strdup and other libc helpers can return ordinary internal-heap allocations.
    if ((uintptr_t)ptr < heap_begin || (uintptr_t)ptr >= heap_end) {
        free(ptr);
        return;
    }
    Block* b = (Block*)ptr - 1;
    allocated -= b->info.size;
    b->info.available = 1;
    for (b = first; b && b->info.next;) {
        if (b->info.available && b->info.next->info.available) {
            b->info.size += sizeof(Block) + b->info.next->info.size;
            b->info.next = b->info.next->info.next;
        } else
            b = b->info.next;
    }
}
void* doom_calloc(size_t count, size_t bytes) {
    if (count && bytes > SIZE_MAX / count)
        return NULL;
    void* ptr = doom_malloc(count * bytes);
    if (ptr)
        memset(ptr, 0, count * bytes);
    return ptr;
}
void* doom_realloc(void* ptr, size_t bytes) {
    if (!ptr)
        return doom_malloc(bytes);
    if (!bytes) {
        doom_free(ptr);
        return NULL;
    }
    if ((uintptr_t)ptr < heap_begin || (uintptr_t)ptr >= heap_end)
        return realloc(ptr, bytes);
    Block* b = (Block*)ptr - 1;
    if (b->info.size >= bytes)
        return ptr;
    void* next = doom_malloc(bytes);
    if (next) {
        memcpy(next, ptr, b->info.size);
        doom_free(ptr);
    }
    return next;
}

DoomHeapStats doom_heap_stats(void) {
    DoomHeapStats stats = {heap_end - heap_begin, allocated, peak, 0, 0};
    for (Block* b = first; b; b = b->info.next) {
        if (!b->info.available)
            continue;
        stats.free_bytes += b->info.size;
        if (b->info.size > stats.largest_free)
            stats.largest_free = b->info.size;
    }
    return stats;
}
