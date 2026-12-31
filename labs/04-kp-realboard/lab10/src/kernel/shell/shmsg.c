#include "prt_typedef.h"
#include "prt_shell.h"
#include "os_attr_armv8_external.h"
#include "prt_task.h"
#include "prt_sem.h"

extern SemHandle sem_uart_rx;
extern U32 UartPrintf(const char *format, ...);
extern void OsDisplayTasksInfo(void);
extern void OsDisplayCurTick(void);
extern void OsBoardHelp(void);
extern void OsBoardHwInfo(void);
extern void OsBoardBench(void);
extern void OsBoardWatchdogInfo(void);
extern void OsBoardWatchdogBite(void);
extern void OsBoardReboot(void);

#include "s11_tick.h"

typedef unsigned __int128 Wide;

/* No libgcc in this kernel. Divide wide products without __udivti3.
 * CNTFRQ and target are 32-bit, so scaling by 10000 fits in 128 bits. */
static int RoundedRatio(Wide numerator, Wide denominator, unsigned long *result)
{
    if (!denominator) return 0;
    numerator += denominator >> 1;
    /* GCC 11 emits libgcc calls for variable 128-bit shifts. Feed the
     * low word into the remainder one bit at a time using fixed shifts. */
    Wide remainder = numerator >> 64;
    if (remainder >= denominator) return 0;
    unsigned long low = (unsigned long)numerator;
    unsigned long quotient = 0;
    for (int i = 0; i < 64; ++i) {
        remainder = (remainder << 1) | (low >> 63);
        low <<= 1;
        quotient <<= 1;
        if (remainder >= denominator) {
            remainder -= denominator;
            quotient |= 1;
        }
    }
    *result = quotient;
    return 1;
}

static void PrintStats(const ShellCB *queue)
{
    unsigned long long snapshot[6];
    S11ReadTickStats(snapshot);
    unsigned long freq = snapshot[0], target = snapshot[1];
    unsigned long cycles = snapshot[2], ticks = snapshot[3];
    U32 dropped = queue->dropped;
    UartPrintf("\nmode=CVAL CNTFRQ=%lu target_hz=%lu cycles=%lu ticks=%lu",
               freq, target, cycles, ticks);

    Wide measured = (Wide)ticks * freq;
    Wide expected = (Wide)cycles * target;
    Wide delta = measured >= expected ? measured - expected : expected - measured;
    unsigned long hundredths, basisPoints;
    if (freq && freq <= 0xffffffffUL && target <= 0xffffffffUL &&
        RoundedRatio(measured * 100, cycles, &hundredths) &&
        RoundedRatio(delta * 10000, expected, &basisPoints)) {
        /* Print digits separately: the kernel formatter has no floating point. */
        UartPrintf(" hz=%lu.%u%u error_pct=%c%lu.%u%u",
                   hundredths / 100, (unsigned)(hundredths / 10 % 10),
                   (unsigned)(hundredths % 10), measured < expected ? '-' : '+',
                   basisPoints / 100, (unsigned)(basisPoints / 10 % 10),
                   (unsigned)(basisPoints % 10));
    } else {
        UartPrintf(" hz=NA error_pct=NA");
    }
    UartPrintf(" missed=%lu events=%lu dropped=%u",
               (unsigned long)snapshot[4], (unsigned long)snapshot[5], dropped);
}

static int CmdEq(const char *buf, U32 len, const char *lit)
{
    U32 i = 0;
    while (lit[i] != '\0') {
        if (i >= len || buf[i] != lit[i]) return 0;
        ++i;
    }
    return i == len;
}


#include "os_cpu_armv8_external.h"

OS_SEC_TEXT void ShellTask(uintptr_t param1, uintptr_t param2, uintptr_t param3, uintptr_t param4)
{
    ShellCB *q = (ShellCB *)param1;
    char cmd[SHELL_SHOW_MAX_LEN];
    U32 n = 0, overflow = 0, afterCR = 0;
    UartPrintf("\nminiEuler # ");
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
            else if (CmdEq(cmd, n, "top"))
                OsDisplayTasksInfo();
            else if (CmdEq(cmd, n, "tick"))
                OsDisplayCurTick();
            else if (CmdEq(cmd, n, "tstat"))
                PrintStats(q);
            else if (CmdEq(cmd, n, "hwinfo"))
                OsBoardHwInfo();
            else if (CmdEq(cmd, n, "bench"))
                OsBoardBench();
            else if (CmdEq(cmd, n, "wdg"))
                OsBoardWatchdogInfo();
            else if (CmdEq(cmd, n, "wdg bite"))
                OsBoardWatchdogBite();
            else if (CmdEq(cmd, n, "reboot"))
                OsBoardReboot();
            else if (CmdEq(cmd, n, "help"))
                OsBoardHelp();
            else if (n) UartPrintf("\nunknown command (try 'help')");
            n = overflow = 0;
            UartPrintf("\nminiEuler # ");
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
    // param.name = "Test1Task";
    param.stackSize = 0x1000; //固定4096，参见prt_task_init.c的OsMemAllocAlign
    param.args[0] = (uintptr_t)shellCB;

    TskHandle tskHandle1;
    ret = PRT_TaskCreate(&tskHandle1, &param);
    if (ret) {
        return ret;
    }

    ret = PRT_TaskResume(tskHandle1);
    if (ret) {
        return ret;
    }
    return OS_OK;
}
