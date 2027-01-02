/* Only linked in the KERNEL_TESTS image. All probes run on the guest CPU. */
#include "prt_task_external.h"
#include "prt_tick.h"
#include "prt_sem.h"
#include "prt_config.h"

extern U32 UartPrintf(const char *fmt, ...);
static SemHandle gate;
static TskHandle worker[2];
static volatile U32 phase, stop, finished[2], turns[2];

#define CHECK(expr) do { if (!(expr)) { UartPrintf("\nFAIL line %u: %s\n", (U32)__LINE__, #expr); return; } } while (0)

static void Worker(uintptr_t id, uintptr_t b, uintptr_t c, uintptr_t d)
{
    if (id == 0) {
        phase = 1;
        CHECK(PRT_TaskDelay(0) == OS_OK);
        CHECK(phase == 2);
        CHECK(GET_TCB_HANDLE(worker[1])->runTicks == OS_TSK_SLICE_TICKS);
    } else {
        CHECK(phase == 1);
        phase = 2;
        CHECK(PRT_SemPost(gate) == OS_OK);
    }

    /* No voluntary yields here. Only the tick can switch between these peers. */
    while (!stop) ++turns[id];
    U32 wait = id == 0 ? 15 : 3;
    U64 start = PRT_TickGetCount();
    CHECK(PRT_TaskDelay(wait) == OS_OK);
    CHECK(PRT_TickGetCount() - start >= wait);
    finished[id] = 1;
}

static void Monitor(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
    OS_TASK_LOCK_DATA++;
    U32 rc = PRT_TaskDelay(1);
    OS_TASK_LOCK_DATA--;
    CHECK(rc == OS_ERRNO_TSK_DELAY_IN_LOCK);
    CHECK(PRT_SemPend(gate, 0) == OS_ERRNO_SEM_UNAVAILABLE);
    CHECK(PRT_SemPend(gate, 80) == OS_OK);
    CHECK(phase == 2 && !turns[1]);
    UartPrintf("\nPASS yield and priority preemption\n");

    /* Sleep past the cancelled semaphore deadline. No stale timer may fire. */
    U64 start = PRT_TickGetCount();
    CHECK(PRT_TaskDelay(100) == OS_OK);
    U64 elapsed = PRT_TickGetCount() - start;
    CHECK(elapsed >= 100);
    U64 t0 = GET_TCB_HANDLE(worker[0])->runTicks;
    U64 t1 = GET_TCB_HANDLE(worker[1])->runTicks;
    CHECK(turns[0] && turns[1] && t0 >= 40 && t1 >= 40);
    CHECK(t0 + t1 >= 99 && t0 + t1 <= elapsed + 1);
    UartPrintf("PASS round robin: %lu + %lu samples, slice=%u\n",
               (unsigned long)t0, (unsigned long)t1, OS_TSK_SLICE_TICKS);

    stop = 1;
    start = PRT_TickGetCount();
    CHECK(PRT_SemPend(gate, 8) == OS_ERRNO_SEM_TIMEOUT);
    CHECK(PRT_TickGetCount() - start >= 8);
    CHECK(finished[1] && !finished[0]);
    CHECK(PRT_SemPost(gate) == OS_OK && PRT_SemPend(gate, 0) == OS_OK);
    CHECK(PRT_TaskDelay(15) == OS_OK && finished[0]);
    UartPrintf("PASS concurrent delays, semaphore timeout and reuse\n");
    extern U32 ResourceTests(void);
    CHECK(ResourceTests() == OS_OK);
    UartPrintf("KERNEL TESTS OK\n");
}

static U32 Start(TskEntryFunc entry, U32 priority, U32 arg, TskHandle *handle)
{
    struct TskInitParam p = {0};
    p.taskEntry = entry;
    p.taskPrio = priority;
    p.stackSize = 4096;
    p.args[0] = arg;
    U32 rc = PRT_TaskCreate(handle, &p);
    return rc ? rc : PRT_TaskResume(*handle);
}

U32 KernelTestInit(void)
{
    TskHandle monitor;
    if (PRT_TaskDelay(1) != OS_ERRNO_TSK_ACTIVE_FAILED) return OS_FAIL;
    return PRT_SemCreate(0, &gate) || Start(Monitor, 5, 0, &monitor) ||
           Start(Worker, 20, 0, &worker[0]) || Start(Worker, 20, 1, &worker[1]);
}
