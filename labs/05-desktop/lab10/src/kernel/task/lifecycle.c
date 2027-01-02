#include "prt_sem_external.h"
#include "prt_config.h"
#include "prt_asm_cpu_external.h"
#include "os_cpu_armv8_external.h"
#include "heap.h"

extern void OsExitOnSystemStack(void) __attribute__((noreturn));
extern void OsFirstTimeSwitch(void);
U64 g_retiredTicks;

/* Called under the IRQ lock, on a stack other than the victim's. */
static void Reap(struct TagTskCb *t)
{
    if (t->taskStatus & OS_TSK_READY) OsTskReadyDel(t);
    if (t->taskStatus & OS_TSK_PEND) ListDelete(&t->pendList);
    if (t->taskStatus & (OS_TSK_DELAY | OS_TSK_TIMEOUT)) ListDelete(&t->timerList);
    t->taskSem = NULL;
    OsMutexOwnerExit(t->taskPid);
    if (t->stackCfgFlg == OS_TSK_STACK_CFG_BY_SYS) OsFree((void *)t->topOfStack);
    g_retiredTicks += t->runTicks;
    t->stackPointer = NULL;
    t->topOfStack = 0;
    t->taskStatus = OS_TSK_UNUSED;
    /* Retire a slot permanently rather than reissuing a wrapped handle. */
    if (t->taskPid <= UINT32_MAX - 256U) {
        t->taskPid += 256U;
        ListAdd(&t->pendList, &g_tskCbFreeList);
    }
    OsMutexRecompute();
}

void OsReapCurrent(void)
{
    Reap(RUNNING_TASK);
    UNI_FLAG &= ~OS_FLG_TSK_REQ;
    OsFirstTimeSwitch();
    __builtin_unreachable();
}

void OsTaskExit(struct TagTskCb *task)
{
    (void)task;
    OsIntLock();
    OsExitOnSystemStack();
}

U32 PRT_TaskDelete(TskHandle pid)
{
    uintptr_t state = OsIntLock();
    struct TagTskCb *t = OsTaskLookup(pid);
    U32 rc = OS_OK;
    if (!t) rc = OS_ERRNO_TSK_ID_INVALID;
    else if (t->protectedTask) rc = OS_ERRNO_TSK_OPERATE_IDLE;
    else if (OS_INT_ACTIVE || OS_TASK_LOCK_DATA) rc = OS_ERRNO_TSK_DELETE_LOCKED;
    else if (t == RUNNING_TASK) OsExitOnSystemStack();
    else {
        Reap(t);
        if (UNI_FLAG & OS_FLG_BGD_ACTIVE) OsTskSchedule();
    }
    OsIntRestore(state);
    return rc;
}

U32 PRT_TaskGetPriority(TskHandle pid, TskPrior *priority)
{
    if (!priority) return OS_ERRNO_TSK_PTR_NULL;
    uintptr_t state = OsIntLock();
    struct TagTskCb *t = OsTaskLookup(pid);
    if (t) *priority = t->priority;
    OsIntRestore(state);
    return t ? OS_OK : OS_ERRNO_TSK_ID_INVALID;
}

U32 PRT_TaskSetPriority(TskHandle pid, TskPrior priority)
{
    if (priority >= OS_TSK_PRIORITY_LOWEST) return OS_ERRNO_TSK_PRIOR_ERROR;
    uintptr_t state = OsIntLock();
    struct TagTskCb *t = OsTaskLookup(pid);
    U32 rc = OS_OK;
    if (!t) rc = OS_ERRNO_TSK_ID_INVALID;
    else if (t->protectedTask) rc = OS_ERRNO_TSK_OPERATE_IDLE;
    else {
        t->basePriority = priority;
        OsMutexRecompute();
        if (UNI_FLAG & OS_FLG_BGD_ACTIVE) OsTskSchedule();
    }
    OsIntRestore(state);
    return rc;
}
