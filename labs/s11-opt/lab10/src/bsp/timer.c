#include "prt_config.h"
#include "os_cpu_armv8.h"
#include "os_cpu_armv8_external.h"
#include "prt_tick.h"
#include "s11_tick.h"

U64 g_timerFrequency;
static U64 g_period, g_nextCompareVal;
static U64 g_startCount, g_startTicks;
static U64 g_missedTicks, g_skipEvents;

static U64 TimerCounter(void)
{
    U64 now;
    OS_EMBED_ASM("isb; mrs %0, cntpct_el0" : "=r"(now) : : "memory");
    return now;
}

/* 保留首个比较值的相位；等于 now 的槽位也已过期。 */
static U64 AdvanceDeadline(U64 previous, U64 period, U64 now, U64 *missed)
{
    U64 next = previous + period;
    U64 lag = now - next;
    *missed = ((S64)lag >= 0) ? lag / period + 1 : 0;
    return next + *missed * period;
}

void CoreTimerInit(void)
{
    OS_EMBED_ASM("msr cntp_ctl_el0, xzr" : : : "memory");
    PRT_ISB();
    OS_EMBED_ASM("mrs %0, cntfrq_el0" : "=r"(g_timerFrequency));
    g_period = g_timerFrequency / OS_TICK_PER_SECOND;
    g_startTicks = PRT_TickGetCount();
    g_startCount = TimerCounter();
    g_nextCompareVal = g_startCount + g_period;
    OS_EMBED_ASM("msr cntp_cval_el0, %0" : : "r"(g_nextCompareVal) : "memory");
    OS_EMBED_ASM("msr cntp_ctl_el0, %0" : : "r"(1UL) : "memory");
    PRT_ISB();
    OS_EMBED_ASM("msr daifclr, #2" : : : "memory");
}

void CoreTimerRearm(void)
{
    U64 missed;
    g_nextCompareVal = AdvanceDeadline(g_nextCompareVal, g_period, TimerCounter(), &missed);
    OS_EMBED_ASM("msr cntp_cval_el0, %0" : : "r"(g_nextCompareVal) : "memory");
    PRT_ISB();
    if (missed != 0) {
        g_missedTicks += missed;
        ++g_skipEvents;
    }
}

void S11ReadTickStats(unsigned long long out[6])
{
    uintptr_t state = OsIntLock();
    out[0] = g_timerFrequency;
    out[1] = OS_TICK_PER_SECOND;
    out[2] = TimerCounter() - g_startCount;
    out[3] = PRT_TickGetCount() - g_startTicks;
    out[4] = g_missedTicks;
    out[5] = g_skipEvents;
    OsIntRestore(state);
}
