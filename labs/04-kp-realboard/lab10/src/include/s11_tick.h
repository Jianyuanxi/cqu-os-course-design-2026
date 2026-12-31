#ifndef S11_TICK_H
#define S11_TICK_H
void CoreTimerRearm(void);

/* CNTFRQ, target Hz, elapsed cycles, logical ticks, missed slots, skip events. */
void S11ReadTickStats(unsigned long long out[6]);
#endif
