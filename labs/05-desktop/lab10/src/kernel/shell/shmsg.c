#include "prt_typedef.h"
#include "prt_shell.h"
#include "os_attr_armv8_external.h"
#include "prt_task_external.h"
#include "prt_sem.h"
#include "prt_tick.h"
#include "os_cpu_armv8_external.h"

extern SemHandle sem_uart_rx;
extern U32 UartPrintf(const char *format, ...);
extern void RunCommand(char *line, U32 length);

#ifdef DESKTOP
extern void DesktopCommand(char *line, U32 length);
#define PROMPT "\nminiEuler # \036"
#else
#define PROMPT "\nminiEuler # "
#endif

OS_SEC_TEXT void ShellTask(uintptr_t param1, uintptr_t param2, uintptr_t param3, uintptr_t param4)
{
    ShellCB *q = (ShellCB *)param1;
    char cmd[SHELL_SHOW_MAX_LEN];
    U32 n = 0, overflow = 0, afterCR = 0;
    UartPrintf(PROMPT);
#ifdef TEST_RX_FULL
    // Test-only barrier: allow IRQs to fill the ring before consuming.
    while (q->dropped < 29) asm volatile("wfi");
#endif
    for (;;) {
        if (PRT_SemPend(sem_uart_rx, OS_WAIT_FOREVER) != OS_OK) {
            UartPrintf("\nRX wait failed\n");
            return;
        }
        uintptr_t state = PRT_HwiLock();
        char c = q->shellBuf[q->shellBufReadOffset];
        q->shellBufReadOffset = (q->shellBufReadOffset + 1) % SHELL_SHOW_MAX_LEN;
        PRT_HwiRestore(state);
        if (afterCR && c == '\n') {
            afterCR = 0;
            continue;
        }
        afterCR = (c == '\r');
        if (c == '\r' || c == '\n' || !c) {
            if (!c) UartPrintf("\nRX error; dropped=%u", q->dropped);
            else if (overflow) UartPrintf("\nline too long");
            else if (n) {
                cmd[n] = 0;
#ifdef DESKTOP
                if (cmd[0] == '@') DesktopCommand(cmd, n);
                else
#endif
                RunCommand(cmd, n);
            }
            n = overflow = 0;
            UartPrintf(PROMPT);
        } else if (!overflow) {
            if (c == '\b' || c == 127) {
                if (n) {
                    --n;
                    UartPrintf("\b \b");
                }
            } else if (n < sizeof(cmd) - 1) {
                cmd[n++] = c;
                UartPrintf("%c", (int)c);
            } else overflow = 1;
        }
    }
}

OS_SEC_TEXT U32 ShellTaskInit(ShellCB *shellCB)
{
    U32 ret = 0;
    struct TskInitParam param = {0};

    // task 1
    // param.stackAddr = 0;
    param.taskEntry = (TskEntryFunc)ShellTask;
    param.taskPrio = 9;
    param.name = "Shell";
    param.stackSize = 0x1000;
    param.args[0] = (uintptr_t)shellCB;

    TskHandle tskHandle1;
    ret = PRT_TaskCreate(&tskHandle1, &param);
    if (ret) {
        return ret;
    }

    GET_TCB_HANDLE(tskHandle1)->protectedTask = true;
    shellCB->shellTaskHandle = tskHandle1;
    ret = PRT_TaskResume(tskHandle1);
    if (ret) {
        return ret;
    }
    return OS_OK;
}
