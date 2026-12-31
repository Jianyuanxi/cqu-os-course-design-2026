#include "os_attr_armv8_external.h"
#include "prt_typedef.h"
#include "prt_config.h"
#include "os_cpu_armv8_external.h"
#include "os_cpu_armv8.h"
#include "cpu_config.h"

#include "s11_tick.h"
extern volatile U32 g_wdgBiteActive;

/* Tick计数 */
OS_SEC_BSS U64 g_uniTicks; //src/core/kernel/sys/prt_sys.c

/*
* 描述：Tick中断的处理函数。扫描任务超时链表、扫描超时软件定时器、扫描TSKMON等。
*/
OS_SEC_TEXT void OsTickDispatcher(void)
{
    uintptr_t intSave;

    intSave = OsIntLock();
    g_uniTicks++;
    OsIntRestore(intSave);

    /* Refresh SBSA Generic Watchdog unless 'wdg bite' demo is active */
    if (!g_wdgBiteActive) {
        *(volatile U32 *)(uintptr_t)WDG_REFRESH_BASE = 0U;
    }

    CoreTimerRearm();
}

/*
* 描述：获取当前的tick计数
*/
OS_SEC_L2_TEXT U64 PRT_TickGetCount(void) //src/core/kernel/sys/prt_sys_time.c
{
    return g_uniTicks;
}


extern U32 UartPrintf(const char *format, ...);
OS_SEC_TEXT void OsDisplayCurTick(void)
{
    UartPrintf("\nCurrent Tick: %lu", (unsigned long)PRT_TickGetCount());
}