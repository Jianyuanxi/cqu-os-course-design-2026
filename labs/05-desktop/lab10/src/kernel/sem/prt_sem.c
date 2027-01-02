#include "prt_sem_external.h"
#include "prt_asm_cpu_external.h"
#include "os_attr_armv8_external.h"
#include "os_cpu_armv8_external.h"

/* 核内信号量最大个数 */
OS_SEC_BSS U16 g_maxSem;


OS_SEC_ALW_INLINE INLINE U32 OsSemPostErrorCheck(struct TagSemCb *semPosted, SemHandle semHandle)
{
    (void)semHandle;
    /* 检查信号量控制块是否UNUSED，排除大部分错误场景 */
    if (semPosted->semStat == OS_SEM_UNUSED) {
        return OS_ERRNO_SEM_INVALID;
    }

    /* post计数型信号量的错误场景, 释放计数型信号量且信号量计数大于最大计数 */
    if ((semPosted)->semCount >= OS_SEM_COUNT_MAX) {
        return OS_ERRNO_SEM_OVERFLOW;
    }

    return OS_OK;
}


/*
* 描述：把当前运行任务挂接到信号量链表上
*/
OS_SEC_L0_TEXT void OsSemPendListPut(struct TagSemCb *semPended, U32 timeOut)
{

    struct TagTskCb *runTsk = RUNNING_TASK;
    struct TagListObject *pendObj = &runTsk->pendList;

    OsTskReadyDel((struct TagTskCb *)runTsk);

    runTsk->taskSem = (void *)semPended;
    runTsk->lastErr = OS_OK;
    if (timeOut != OS_WAIT_FOREVER) {
        TSK_STATUS_SET(runTsk, OS_TSK_TIMEOUT);
        OsTskTimerAdd(runTsk, timeOut);
    }

    TSK_STATUS_SET(runTsk, OS_TSK_PEND);
    /* Keep FIFO ordering; choose the effective priority at handoff. */
    ListTailAdd(pendObj, &semPended->semList);

}

/*
* 描述：从非空信号量链表上摘首个任务放入到ready队列
*/
OS_SEC_L0_TEXT struct TagTskCb *OsSemPendListGet(struct TagSemCb *semPended)
{
    struct TagTskCb *taskCb = GET_TCB_PEND(LIST_FIRST(&(semPended->semList)));

    if (semPended->semMode == SEM_MODE_PRIOR) {
        struct TagTskCb *waiter;
        LIST_FOR_EACH(waiter, &semPended->semList, struct TagTskCb, pendList) {
            if (waiter->priority < taskCb->priority) taskCb = waiter;
        }
    }
    ListDelete(&taskCb->pendList);
    /* 如果阻塞的任务属于定时等待的任务时候，去掉其定时等待标志位，并将其从去除 */
    if (TSK_STATUS_TST(taskCb, OS_TSK_TIMEOUT)) {
        OS_TSK_DELAY_LOCKED_DETACH(taskCb);
    }

    /* 必须先去除 OS_TSK_TIMEOUT 态，再入队[睡眠时是先出ready队，再置OS_TSK_TIMEOUT态] */
    TSK_STATUS_CLEAR(taskCb, OS_TSK_TIMEOUT | OS_TSK_PEND);
    taskCb->taskSem = NULL;
    /* 如果去除信号量阻塞位后，该任务不处于阻塞态则将该任务挂入就绪队列并触发任务调度 */
    if (!TSK_STATUS_TST(taskCb, OS_TSK_SUSPEND)) {
        OsTskReadyAddBgd(taskCb);
    }

    return taskCb;
}

OS_SEC_L0_TEXT U32 OsSemPendParaCheck(U32 timeout)
{
    if (timeout == 0) {
        return OS_ERRNO_SEM_UNAVAILABLE;
    }

    if (OS_TASK_LOCK_DATA != 0) {
        return OS_ERRNO_SEM_PEND_IN_LOCK;
    }
    return OS_OK;
}

OS_SEC_L0_TEXT bool OsSemPendNotNeedSche(struct TagSemCb *semPended, struct TagTskCb *runTsk)
{
    if (semPended->semCount > 0) {
        semPended->semCount--;
        semPended->semOwner = runTsk->taskPid;

        return TRUE;
    }
    return FALSE;
}

/*
* 描述：指定信号量的P操作
*/
OS_SEC_L0_TEXT U32 PRT_SemPend(SemHandle semHandle, U32 timeout)
{
    uintptr_t intSave;
    U32 ret;
    struct TagTskCb *runTsk = NULL;
    struct TagSemCb *semPended = NULL;

    if (semHandle >= (SemHandle)g_maxSem) {
        return OS_ERRNO_SEM_INVALID;
    }

    semPended = GET_SEM(semHandle);

    intSave = OsIntLock();
    if (semPended->semStat == OS_SEM_UNUSED) {
        OsIntRestore(intSave);
        return OS_ERRNO_SEM_INVALID;
    }

    if (OS_INT_ACTIVE) {
        OsIntRestore(intSave);
        return OS_ERRNO_SEM_PEND_INTERR;
    }
    if (!(UNI_FLAG & OS_FLG_BGD_ACTIVE)) {
        OsIntRestore(intSave);
        return OS_ERRNO_TSK_ACTIVE_FAILED;
    }

    runTsk = (struct TagTskCb *)RUNNING_TASK;

    if (OsSemPendNotNeedSche(semPended, runTsk) == TRUE) {
        OsIntRestore(intSave);
        return OS_OK;
    }

    ret = OsSemPendParaCheck(timeout);
    if (ret != OS_OK) {
        OsIntRestore(intSave);
        return ret;
    }
    /* Idle 必须始终就绪，保证最后一个普通任务也能安全阻塞。 */
    if (runTsk->taskPid == IDLE_TASK_ID) {
        OsIntRestore(intSave);
        return OS_ERRNO_TSK_OPERATE_IDLE;
    }
    if (semPended->semType == SEM_TYPE_BIN) {
        /* Reject recursive acquisition and wait cycles. */
        struct TagSemCb *lock = semPended;
        while (lock && lock->semType == SEM_TYPE_BIN) {
            struct TagTskCb *owner = OsTaskLookup(lock->semOwner);
            if (!owner || owner == runTsk) {
                OsIntRestore(intSave);
                return OS_ERRNO_SEM_INPUT_ERROR;
            }
            lock = owner->taskSem;
        }
    }
    OsSemPendListPut(semPended, timeout);
    if (semPended->semType == SEM_TYPE_BIN) OsMutexRecompute();
    OsTskScheduleFastPs(intSave);
    ret = runTsk->lastErr;
    OsIntRestore(intSave);
    return ret;
}

U32 PRT_MutexCreate(SemHandle *handle)
{
    return OsSemCreate(1, SEM_TYPE_BIN, SEM_MODE_PRIOR, handle, 0);
}

/* Called with IRQs masked. Rebuild donations from all live waits. No stale
 * boost survives a timeout, a priority change, an unlock or task deletion. */
void OsMutexRecompute(void)
{
    for (U32 i = 0; i <= g_tskMaxNum; ++i)
        g_tskCbArray[i].priority = g_tskCbArray[i].basePriority;
    for (U32 pass = 0; pass <= g_tskMaxNum; ++pass) {
        bool changed = false;
        for (U32 i = 0; i <= g_tskMaxNum; ++i) {
            struct TagTskCb *t = &g_tskCbArray[i];
            struct TagSemCb *lock = t->taskSem;
            if (!lock || lock->semType != SEM_TYPE_BIN) continue;
            struct TagTskCb *owner = OsTaskLookup(lock->semOwner);
            if (owner && owner->priority > t->priority) {
                owner->priority = t->priority;
                changed = true;
            }
        }
        if (!changed) break;
    }
    OsTskHighestSet();
}

static void Release(struct TagSemCb *s)
{
    if (!ListEmpty(&s->semList)) {
        s->semOwner = OsSemPendListGet(s)->taskPid;
    } else {
        ++s->semCount;
        s->semOwner = OS_INVALID_OWNER_ID;
    }
}

void OsMutexOwnerExit(TskHandle owner)
{
    for (U32 i = 0; i < g_maxSem; ++i) {
        struct TagSemCb *s = GET_SEM(i);
        if (s->semStat == OS_SEM_USED && s->semType == SEM_TYPE_BIN && s->semOwner == owner)
            Release(s);
    }
}

U32 PRT_SemPost(SemHandle handle)
{
    if (handle >= g_maxSem) return OS_ERRNO_SEM_INVALID;
    uintptr_t state = OsIntLock();
    struct TagSemCb *s = GET_SEM(handle);
    U32 rc = OsSemPostErrorCheck(s, handle);
    bool mutex = s->semType == SEM_TYPE_BIN;
    if (rc == OS_OK && mutex) {
        if (OS_INT_ACTIVE) rc = OS_ERRNO_SEM_MUTEX_POST_INTERR;
        else if (!RUNNING_TASK || s->semOwner != RUNNING_TASK->taskPid)
            rc = OS_ERRNO_SEM_MUTEX_NOT_OWNER_POST;
    }
    if (rc == OS_OK) {
        bool wake = !ListEmpty(&s->semList);
        Release(s);
        if (mutex) OsMutexRecompute();
        if (wake || mutex) OsTskScheduleFastPs(state);
    }
    OsIntRestore(state);
    return rc;
}
