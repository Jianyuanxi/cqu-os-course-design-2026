#include "prt_task_external.h"
#include "prt_asm_cpu_external.h"
#include "os_cpu_armv8_external.h"
#include "prt_config.h"
#include "prt_tick.h"
#include "prt_sem_external.h"

/* 单核。所有队列操作都在 IRQ 关闭时执行。相同截止时间按入队顺序唤醒。 */
static struct TagListObject timers = LIST_OBJECT_INIT(timers);

void OsTskTimerAdd(struct TagTskCb *task, uintptr_t timeout)
{
    U64 now = PRT_TickGetCount();
    task->expirationTick = now + timeout;
    struct TagListObject *pos = timers.next;
    while (pos != &timers) {
        struct TagTskCb *other = LIST_COMPONENT(pos, struct TagTskCb, timerList);
        /* 按剩余时间排序，允许 64 位计数器回绕。 */
        if (other->expirationTick - now > timeout) break;
        pos = pos->next;
    }
    ListTailAdd(&task->timerList, pos);
}

static void RotateReady(struct TagTskCb *task)
{
    task->sliceTicks = 0;
    ListDelete(&task->pendList);
    ListTailAdd(&task->pendList, &g_runQueue);
    /* 最高优先级仍优先，同级选队列中最靠前的任务。 */
    OsTskSchedule();
}

U32 PRT_TaskDelay(U32 tick)
{
    uintptr_t state = OsIntLock();
    U32 rc = OS_OK;
    if (OS_INT_ACTIVE) {
        rc = OS_ERRNO_TSK_DELAY_IN_INT;
    } else if (!(UNI_FLAG & OS_FLG_BGD_ACTIVE)) {
        rc = OS_ERRNO_TSK_ACTIVE_FAILED;
    } else if (OS_TASK_LOCK_DATA) {
        rc = OS_ERRNO_TSK_DELAY_IN_LOCK;
    } else if (RUNNING_TASK->taskPid == IDLE_TASK_ID) {
        rc = OS_ERRNO_TSK_OPERATE_IDLE;
    } else if (!tick) {
        RotateReady(RUNNING_TASK);
    } else {
        OsTskReadyDel(RUNNING_TASK);
        TSK_STATUS_SET(RUNNING_TASK, OS_TSK_DELAY);
        OsTskTimerAdd(RUNNING_TASK, tick);
        OsTskSchedule();
    }
    OsIntRestore(state);
    return rc;
}

/* 每次 Tick 加一后调用一次，使用中断前正在运行的任务做 CPU 采样。 */
void OsTaskScan(void)
{
    struct TagTskCb *current = RUNNING_TASK;
    current->runTicks++;
    while (!ListEmpty(&timers)) {
        struct TagTskCb *task = LIST_COMPONENT(timers.next, struct TagTskCb, timerList);
        if (task->expirationTick != PRT_TickGetCount()) break;
        ListDelete(&task->timerList);
        if (TSK_STATUS_TST(task, OS_TSK_TIMEOUT)) {
            /* 超时先于 Post，必须同时摘除信号量等待节点。 */
            ListDelete(&task->pendList);
            task->taskSem = NULL;
            task->lastErr = OS_ERRNO_SEM_TIMEOUT;
            OsMutexRecompute();
        }
        TSK_STATUS_CLEAR(task, OS_TSK_DELAY | OS_TSK_PEND | OS_TSK_TIMEOUT);
        if (!(task->taskStatus & OS_TSK_BLOCK)) OsTskReadyAdd(task);
    }
    if (current->taskPid != IDLE_TASK_ID && current->sliceTicks < OS_TSK_SLICE_TICKS) {
        ++current->sliceTicks;
    }
    if (current->sliceTicks >= OS_TSK_SLICE_TICKS && !OS_TASK_LOCK_DATA) {
        RotateReady(current);
    } else if (g_highestTask != current) {
        OsTskSchedule();
    }
}
