#include "prt_config.h"
#include "os_cpu_armv8.h"
#include "os_cpu_armv8_external.h"
#include "prt_tick.h"
#include "s11_tick.h"

U64 g_timerFrequency;
static U64 g_period;
static U64 g_missedTicks, g_skipEvents, g_injected;

#if S11_CVAL
static U64 g_nextCompareVal;

/* 保留首个比较值的相位；等于 now 的槽位也已过期。 */
static U64 AdvanceDeadline(U64 previous, U64 period, U64 now, U64 *missed)
{
    U64 next = previous + period;
    U64 lag = now - next;
    *missed = ((S64)lag >= 0) ? lag / period + 1 : 0;
    return next + *missed * period;
}
#endif

void CoreTimerInit(void)
{
    OS_EMBED_ASM("msr cntp_ctl_el0, xzr" : : : "memory");
    PRT_ISB();
    OS_EMBED_ASM("mrs %0, cntfrq_el0" : "=r"(g_timerFrequency));
    g_period = g_timerFrequency / OS_TICK_PER_SECOND;
#if S11_CVAL
    g_nextCompareVal = S11Counter() + g_period;
    OS_EMBED_ASM("msr cntp_cval_el0, %0" : : "r"(g_nextCompareVal) : "memory");
#else
    OS_EMBED_ASM("msr cntp_tval_el0, %0" : : "r"(g_period) : "memory");
#endif
    OS_EMBED_ASM("msr cntp_ctl_el0, %0" : : "r"(1UL) : "memory");
    PRT_ISB();
    OS_EMBED_ASM("msr daifclr, #2" : : : "memory");
}

void CoreTimerRearm(U64 tick)
{
#if S11_DELAY
    if (tick % 50 == 0) {
        U64 begin = S11Counter();
        while (S11Counter() - begin < 3 * g_period) {}
        ++g_injected;
    }
#else
    (void)tick;
#endif
#if S11_CVAL
    U64 missed;
    g_nextCompareVal = AdvanceDeadline(g_nextCompareVal, g_period, S11Counter(), &missed);
    OS_EMBED_ASM("msr cntp_cval_el0, %0" : : "r"(g_nextCompareVal) : "memory");
    if (missed != 0) {
        g_missedTicks += missed;
        ++g_skipEvents;
    }
#else
    /* 对照沿用相对重装：IRQ 延迟会随这次 TVAL 写入传递到下一拍。 */
    OS_EMBED_ASM("msr cntp_ctl_el0, xzr" : : : "memory");
    PRT_ISB();
    OS_EMBED_ASM("msr cntp_tval_el0, %0" : : "r"(g_period) : "memory");
    OS_EMBED_ASM("msr cntp_ctl_el0, %0" : : "r"(1UL) : "memory");
#endif
    PRT_ISB();
}

void S11ReadSample(struct S11Sample *sample)
{
    uintptr_t state = OsIntLock();
    sample->counter = S11Counter();
    sample->ticks = PRT_TickGetCount();
    sample->missed = g_missedTicks;
    sample->events = g_skipEvents;
    sample->injected = g_injected;
    OsIntRestore(state);
}
