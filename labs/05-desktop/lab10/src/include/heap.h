#ifndef MINIEULER_HEAP_H
#define MINIEULER_HEAP_H
#include "prt_typedef.h"
struct HeapStats {
    U32 total, used, available, largest, peak, allocations;
};
void *OsAlloc(size_t bytes);
bool OsFree(void *ptr);
struct HeapStats OsHeapStats(void);
#endif
