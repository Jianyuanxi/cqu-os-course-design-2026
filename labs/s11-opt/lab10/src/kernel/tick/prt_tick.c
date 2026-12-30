#include "os_attr_armv8_external.h"
#include "prt_typedef.h"
#include "prt_config.h"
#include "os_cpu_armv8_external.h"
#include "os_cpu_armv8.h"

#include "s11_tick.h"

OS_SEC_BSS U64 g_uniTicks;

OS_SEC_TEXT void OsTickDispatcher(void)
{
    /* IRQ 入口已屏蔽中断；跳过硬件槽位不补加逻辑 Tick。 */
    ++g_uniTicks;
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
