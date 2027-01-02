#include "heap.h"
#include "os_cpu_armv8_external.h"

/* Each block occupies a multiple of 16 bytes including its header. */
typedef struct Block {
    size_t span;
    size_t request;  /* zero for a free block */
} Block;
_Static_assert(sizeof(Block) == 16, "requires AArch64");
extern unsigned char __HEAP_INIT[], __HEAP_END[];
static Block *first;
static U32 used, peak, allocations;

static size_t Capacity(void)
{
    return (uintptr_t)__HEAP_END - (uintptr_t)__HEAP_INIT;
}

static Block *Next(Block *b)
{
    uintptr_t next = (uintptr_t)b + b->span;
    return next < (uintptr_t)__HEAP_END ? (Block *)next : NULL;
}

static Block *First(void)
{
    if (!first) {
        first = (Block *)__HEAP_INIT;
        *first = (Block){Capacity(), 0};
    }
    return first;
}

void *OsAlloc(size_t bytes)
{
    if (bytes == 0 || bytes > Capacity() - sizeof(Block)) return NULL;
    size_t span = ((bytes + 15) & ~(size_t)15) + sizeof(Block);
    uintptr_t key = OsIntLock();
    void *result = NULL;
    for (Block *b = First(); b; b = Next(b)) {
        if (b->request || b->span < span) continue;
        if (b->span - span >= sizeof(Block) + 16) {
            Block *split = (Block *)((uintptr_t)b + span);
            *split = (Block){b->span - span, 0};
            b->span = span;
        }
        b->request = bytes;
        used += b->span;
        if (used > peak) peak = used;
        ++allocations;
        result = b + 1;
        break;
    }
    OsIntRestore(key);
    return result;
}

bool OsFree(void *ptr)
{
    uintptr_t key = OsIntLock();
    bool released = false;
    Block *prev = NULL;
    /* Match a live payload exactly. Never interpret an arbitrary pointer as a header. */
    for (Block *b = First(); b; prev = b, b = Next(b)) {
        if (b + 1 != ptr || !b->request) continue;
        used -= b->span;
        --allocations;
        b->request = 0;
        Block *next = Next(b);
        if (next && !next->request) b->span += next->span;
        if (prev && !prev->request) prev->span += b->span;
        released = true;
        break;
    }
    OsIntRestore(key);
    return released;
}

struct HeapStats OsHeapStats(void)
{
    uintptr_t key = OsIntLock();
    struct HeapStats s = {Capacity(), used, Capacity()-used, 0, peak, allocations};
    for (Block *b = First(); b; b = Next(b)) {
        if (!b->request && b->span - sizeof(Block) > s.largest)
            s.largest = b->span - sizeof(Block);
    }
    OsIntRestore(key);
    return s;
}
