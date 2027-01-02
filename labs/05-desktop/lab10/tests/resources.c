#include "prt_sem.h"
#include "prt_task_external.h"
#include "heap.h"
#include "ramfs.h"

extern U32 UartPrintf(const char *fmt, ...);
#define REQUIRE(expr) do { if (!(expr)) { UartPrintf("FAIL services line %u: %s\n", (U32)__LINE__, #expr); return OS_FAIL; } } while (0)

static SemHandle mutex, signal;
static volatile U32 lowPriority, mediumRan, restored, timeouts, returns;
static volatile bool firstWasLow;

static U32 Spawn(TskEntryFunc entry, TskPrior prio, TskHandle *pid)
{
    struct TskInitParam p = {.taskEntry = entry, .taskPrio = prio, .stackSize = 4096};
    U32 rc = PRT_TaskCreate(pid, &p);
    return rc ? rc : PRT_TaskResume(*pid);
}

static void EndImmediately(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
    ++returns;
    if (returns & 1) PRT_TaskDelete(RUNNING_TASK->taskPid);
}

static void Low(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
    if (PRT_SemPend(mutex, 0) || PRT_SemPost(signal)) return;
    /* The monitor preempts at Post, starts Medium and then blocks on our mutex. */
    firstWasLow = !mediumRan;
    lowPriority = RUNNING_TASK->priority;
    if (PRT_SemPost(mutex)) return;
    restored = RUNNING_TASK->priority;
    PRT_SemPost(signal);
}

static void Medium(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
    mediumRan = 1;
}

static void TimedWaiter(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
    if (PRT_SemPend(mutex, 20) == OS_ERRNO_SEM_TIMEOUT) ++timeouts;
}

static void Owner(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
    if (!PRT_SemPend(mutex, 0)) PRT_TaskDelay(500);
}

static U32 MutexTests(void)
{
    TskHandle low, med, waiter;
    REQUIRE(!PRT_MutexCreate(&mutex) && !PRT_SemCreate(0, &signal));
    REQUIRE(!Spawn(Low, 40, &low));
    REQUIRE(!PRT_SemPend(signal, 100));
    REQUIRE(PRT_SemPost(mutex) == OS_ERRNO_SEM_MUTEX_NOT_OWNER_POST);
    REQUIRE(!Spawn(Medium, 20, &med));
    REQUIRE(!PRT_SemPend(mutex, 100));
    REQUIRE(firstWasLow && lowPriority == 5 && !mediumRan);
    REQUIRE(PRT_SemPend(mutex, 1) == OS_ERRNO_SEM_INPUT_ERROR);
    REQUIRE(!PRT_SemPost(mutex));
    REQUIRE(!PRT_SemPend(signal, 100));
    REQUIRE(restored == 40 && mediumRan);
    REQUIRE(!PRT_TaskDelay(3) && !OsTaskLookup(low));
    UartPrintf("PASS priority inversion: 40 -> %u -> %u, owner ran before medium\n",
               lowPriority, restored);

    REQUIRE(!PRT_SemPend(mutex, 0));
    REQUIRE(!Spawn(TimedWaiter, 2, &waiter) && RUNNING_TASK->priority == 2);
    REQUIRE(!PRT_TaskSetPriority(waiter, 3) && RUNNING_TASK->priority == 3);
    REQUIRE(!PRT_TaskDelete(waiter) && RUNNING_TASK->priority == 5);
    REQUIRE(!Spawn(TimedWaiter, 1, &waiter) && RUNNING_TASK->priority == 1);
    REQUIRE(!PRT_TaskDelay(25) && timeouts == 1 && RUNNING_TASK->priority == 5);
    REQUIRE(!PRT_SemPost(mutex));
    REQUIRE(!Spawn(Owner, 2, &low));
    REQUIRE(PRT_SemPend(mutex, 0) == OS_ERRNO_SEM_UNAVAILABLE);
    REQUIRE(!PRT_TaskDelete(low) && !PRT_SemPend(mutex, 0) && !PRT_SemPost(mutex));
    UartPrintf("PASS mutex ownership, timeout, reprioritization and deletion\n");
    return OS_OK;
}

static bool preserved;
static void VerifyFile(const char *name, const char *data, U32 bytes)
{
    preserved = bytes == 4 && data[0] == 't' && data[1] == 'e' &&
                data[2] == 's' && data[3] == 't';
}

static U32 HeapTests(void)
{
    struct HeapStats base = OsHeapStats();
    void *a = OsAlloc(1), *b = OsAlloc(513), *c = OsAlloc(64);
    REQUIRE(a && b && c && !(((uintptr_t)a | (uintptr_t)b | (uintptr_t)c) & 15));
    REQUIRE(!OsAlloc(0) && !OsAlloc(SIZE_MAX) && !OsFree((char *)b + 1));
    REQUIRE(OsFree(b) && !OsFree(b) && OsFree(a) && OsFree(c));
    REQUIRE(OsHeapStats().largest == base.largest);
    REQUIRE(RamFsChange(FS_WRITE, "keep", "test") == FS_OK);
    /* Earlier worker exits can leave multiple non-adjacent free ranges. */
    void *full[32];
    U32 filled = 0;
    while (OsHeapStats().largest) {
        REQUIRE(filled < 32);
        full[filled] = OsAlloc(OsHeapStats().largest);
        REQUIRE(full[filled] != NULL);
        ++filled;
    }
    REQUIRE(filled && !OsAlloc(1));
    REQUIRE(RamFsChange(FS_WRITE, "keep", "other") == FS_NOMEM);
    REQUIRE(!RamFsVisit("keep", VerifyFile) && preserved);
    TskHandle pid;
    REQUIRE(Spawn(EndImmediately, 1, &pid) == OS_ERRNO_TSK_NO_MEMORY);
    while (filled) REQUIRE(OsFree(full[--filled]));
    static char text[FS_LIMIT+1];
    for (U32 i = 0; i < FS_LIMIT; ++i) text[i] = 'a';
    REQUIRE(RamFsChange(FS_APPEND, "keep", text + 4) == FS_OK);
    REQUIRE(RamFsChange(FS_APPEND, "keep", "x") == FS_TOO_BIG);
    REQUIRE(RamFsChange(FS_DELETE, "keep", NULL) == FS_OK);
    REQUIRE(OsHeapStats().used == base.used && OsHeapStats().largest == base.largest);
    UartPrintf("PASS heap alignment, invalid free, coalescing, OOM rollback, file limit\n");
    return OS_OK;
}

static U32 HierarchyTests(void)
{
    struct HeapStats base = OsHeapStats();
    FsInfo info;
    FsStat st;
    char cwd[FS_PATH_MAX];
    REQUIRE(RamFsGetInfo(&info) == FS_OK && info.usedNodes == 0);
    U32 v0 = info.version;
    REQUIRE(RamFsMkdirP("a/b/c", cwd, sizeof(cwd)) == FS_OK);
    REQUIRE(cwd[0] == '/' && cwd[1] == 'a' && cwd[2] == '/' && cwd[3] == 'b' && cwd[4] == '/' && cwd[5] == 'c' && cwd[6] == 0);
    REQUIRE(RamFsGetInfo(&info) == FS_OK && info.version > v0 && info.dirCount == 3);
    REQUIRE(RamFsChdir("a/b/c") == FS_OK);
    REQUIRE(RamFsChange(FS_WRITE, "f", "hello") == FS_OK);
    REQUIRE(RamFsChange(FS_RMDIR, "/a/b", NULL) == FS_BUSY);
    REQUIRE(RamFsMove("/a/b", "/a/b/c/loop") == FS_INVALID);
    /* Move ancestor of cwd and ensure cwd path updates automatically. */
    REQUIRE(RamFsMove("/a", "/moved") == FS_OK);
    REQUIRE(RamFsGetCwd(cwd, sizeof(cwd)) == FS_OK);
    REQUIRE(cwd[0] == '/' && cwd[1] == 'm' && cwd[2] == 'o' && cwd[3] == 'v' && cwd[4] == 'e' && cwd[5] == 'd' &&
            cwd[6] == '/' && cwd[7] == 'b' && cwd[8] == '/' && cwd[9] == 'c' && cwd[10] == 0);
    REQUIRE(RamFsStat("/moved/b/c/f", &st) == FS_OK && st.size == 5);
    REQUIRE(RamFsChdir("/") == FS_OK);
    REQUIRE(RamFsRemoveTree("/moved") == FS_OK);
    REQUIRE(RamFsGetInfo(&info) == FS_OK && info.usedNodes == 0);
    REQUIRE(OsHeapStats().used == base.used && OsHeapStats().largest == base.largest);
    UartPrintf("PASS hierarchical fs, mkdir -p, cycle guard, ancestor move cwd update, rm -r\n");
    return OS_OK;
}

U32 ResourceTests(void)
{
    struct HeapStats base = OsHeapStats();
    REQUIRE(!HeapTests());
    REQUIRE(!HierarchyTests());
    REQUIRE(!MutexTests());
    TskHandle pid, previous = UINT32_MAX;
    for (U32 i = 0; i < 100; ++i) {
        REQUIRE(!Spawn(EndImmediately, 1, &pid));
        REQUIRE(previous != pid && !OsTaskLookup(pid));
        REQUIRE(PRT_TaskResume(pid) == OS_ERRNO_TSK_ID_INVALID);
        previous = pid;
    }
    REQUIRE(returns == 100);
    TskHandle tasks[32];
    U32 n = 0, rc = OS_OK;
    while (n < 32 && !(rc = Spawn(EndImmediately, 50, &tasks[n]))) ++n;
    REQUIRE(n > 0 && rc == OS_ERRNO_TSK_TCB_UNAVAILABLE);
    for (U32 i = 0; i < n; ++i) REQUIRE(!PRT_TaskDelete(tasks[i]));
    REQUIRE(OsHeapStats().used == base.used && OsHeapStats().largest == base.largest);
    UartPrintf("PASS 100 stack reclaims, TCB exhaustion, heap used=%u restored\n", base.used);
    return OS_OK;
}
