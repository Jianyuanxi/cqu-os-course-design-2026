#ifndef S11_TICK_H
#define S11_TICK_H

#include "prt_typedef.h"

struct S11Sample {
    U64 counter;
    U64 ticks;
    U64 missed;
    U64 events;
    U64 injected;
};

extern U64 g_timerFrequency;
void CoreTimerInit(void);
void CoreTimerRearm(U64 tick);
void S11ReadSample(struct S11Sample *sample);

static inline U64 S11Counter(void)
{
    U64 now;
    OS_EMBED_ASM("isb; mrs %0, cntpct_el0" : "=r"(now) : : "memory");
    return now;
}

#endif
