#include "prt_task_external.h"
#include "prt_typedef.h"
#include "os_attr_armv8_external.h"
#include "prt_asm_cpu_external.h"
#include "os_cpu_armv8_external.h"
#include "prt_amp_task_internal.h"
#include "prt_config.h"

OS_SEC_BSS struct TagOsRunQue g_runQueue;  // 核的局部运行队列

/*
* 描述：将任务添加到就绪队列, 调用者确保不会换核，并锁上rq
*/
OS_SEC_L0_TEXT void OsTskReadyAdd(struct TagTskCb *task)
{
    struct TagOsRunQue *rq = &g_runQueue;
    TSK_STATUS_SET(task, OS_TSK_READY);

    OS_TSK_EN_QUE(rq, task, 0);
    OsTskHighestSet();

    return;
}

/*
* 描述：将任务从就绪队列中移除，关中断外部保证
*/
OS_SEC_L0_TEXT void OsTskReadyDel(struct TagTskCb *taskCb)
{
    struct TagOsRunQue *runQue = &g_runQueue;
    TSK_STATUS_CLEAR(taskCb, OS_TSK_READY);
    taskCb->sliceTicks = 0;

    OS_TSK_DE_QUE(runQue, taskCb, 0);
    OsTskHighestSet();

    return;
}

// src/core/kernel/task/prt_amp_task.c
/*
* 描述：如果快速切换后只有中断恢复，使用此接口
*/
OS_SEC_TEXT void OsTskScheduleFastPs(uintptr_t intSave)
{
    /* Find the highest task */
    OsTskHighestSet();

    /* In case that running is not highest then reschedule */
    if ((g_highestTask != RUNNING_TASK) && (g_uniTaskLock == 0)) {
        UNI_FLAG |= OS_FLG_TSK_REQ;

        /* only if there is not HWI or TICK the trap */
        if (OS_INT_INACTIVE) {
            OsTaskTrapFastPs(intSave);
        }
    }
}

extern U32 UartPrintf(const char *format, ...);
static const char *TaskState(U32 status)
{
    if (status & OS_TSK_RUNNING) return "RUN";
    if (status & OS_TSK_READY) return "READY";
    if (status & OS_TSK_DELAY) return "SLEEP";
    if (status & OS_TSK_PEND) return "WAIT";
    if (status & OS_TSK_SUSPEND) return "SUSPEND";
    return "EXIT";
}

/* 同一时刻采样，退出临界区后才访问慢速串口。排除最后一个占位 TCB。 */
extern U64 g_retiredTicks;
OS_SEC_TEXT void OsDisplayTasksInfo(U32 mode)
{
    struct Sample {
        U64 ticks;
        U32 pid, priority, stack, status, base;
        char name[OS_TSK_NAME_LEN];
    } rows[g_tskMaxNum + 1];
    U32 count = 0;
    U64 total = 0;
    uintptr_t state = OsIntLock();
    U64 retired = g_retiredTicks;
    for (U32 i = 0; i <= g_tskMaxNum; ++i) {
        struct TagTskCb *t = &g_tskCbArray[i];
        if (TSK_IS_UNUSED(t) || (!mode && !(t->taskStatus & OS_TSK_READY))) continue;
        struct Sample *row = &rows[count++];
        row->ticks = t->runTicks;
        row->pid = t->taskPid;
        row->priority = t->priority;
        row->base = t->basePriority;
        row->stack = t->stackSize;
        row->status = t->taskStatus;
        for (U32 j = 0; j < sizeof(row->name); ++j) row->name[j] = t->name[j];
        total += t->runTicks;
    }
    OsIntRestore(state);

    if (mode == 2) {
        UartPrintf("\nPID\tName\tState\tBase\tEffective\tTicks");
    } else if (mode == 1) {
        total += retired;
        UartPrintf("\nSamples: %lu  Slice: %u ticks\nPID\tState\tTicks\tCPU (sampled)",
                   (unsigned long)total, OS_TSK_SLICE_TICKS);
    } else {
        UartPrintf("\nPID\t\tPriority\tStack Size");
    }
    for (U32 i = 0; i < count; ++i) {
        const struct Sample *r = &rows[i];
        if (mode == 2) {
            UartPrintf("\n%u\t%s\t%s\t%u\t%u\t\t%lu", r->pid, r->name,
                       TaskState(r->status), r->base, r->priority, (unsigned long)r->ticks);
        } else if (mode == 1) {
            U32 perMille = total ? (r->ticks * 1000 + total / 2) / total : 0;
            UartPrintf("\n%u\t%s\t%lu\t%u.%u%%", r->pid, TaskState(r->status),
                       (unsigned long)r->ticks, perMille / 10, perMille % 10);
        } else {
            UartPrintf("\n%u\t\t%u\t\t%u", r->pid, r->priority, r->stack);
        }
    }
    if (mode == 1 && retired) UartPrintf("\nExited tasks: %lu samples", (unsigned long)retired);
    if (!mode) UartPrintf("\nTotal %u tasks", count);
}
