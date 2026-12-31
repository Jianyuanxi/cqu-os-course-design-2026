#include "prt_typedef.h"
#include "s11_tick.h"
#include "cpu_config.h"
#include "prt_gic_external.h"

extern U32 PRT_Printf(const char *format, ...);
extern U32 PRT_UartInit(void);
extern U32 OsHwiInit(void);

#include "prt_config.h"

S32 main(void)
{
    // 初始化GIC
    OsGicConfigRegister((uintptr_t)OS_GIC_BASE_ADDR, (uintptr_t)OS_GICR_OFFSET, (uintptr_t)OS_GICR_STRIDE);
    OsHwiInit();

    // OsGicClearInt(TEST_CLK_INT); // 清除中断
    OsGicEnableInt(TEST_CLK_INT);


    // 启用Timer
    CoreTimerInit();

    PRT_UartInit();

    PRT_Printf("            _       _ _____      _             _             _   _ _   _ _   _           \n");
    PRT_Printf("  _ __ ___ (_)_ __ (_) ____|   _| | ___ _ __  | |__  _   _  | | | | \\ | | | | | ___ _ __ \n");
    PRT_Printf(" | '_ ` _ \\| | '_ \\| |  _|| | | | |/ _ \\ '__| | '_ \\| | | | | |_| |  \\| | | | |/ _ \\ '__|\n");
    PRT_Printf(" | | | | | | | | | | | |__| |_| | |  __/ |    | |_) | |_| | |  _  | |\\  | |_| |  __/ |   \n");
    PRT_Printf(" |_| |_| |_|_|_| |_|_|_____\\__,_|_|\\___|_|    |_.__/ \\__, | |_| |_|_| \\_|\\___/ \\___|_|   \n");
    PRT_Printf("                                                     |___/                               \n");

    // PRT_Printf("ctr-a h: print help of qemu emulator. ctr-a x: quit emulator.\n\n");

    PRT_Printf("rate=%u freq=%lu\n", (unsigned)OS_TICK_PER_SECOND,
               (unsigned long)g_timerFrequency);
    struct S11Sample first, last;
    S11ReadSample(&first);
    for (unsigned i = 1; i <= 10; ++i) {
        while (S11Counter() - first.counter < i * g_timerFrequency / 20) {}
        S11ReadSample(&last);
        PRT_Printf("sample=%u cycles=%lu ticks=%lu\n", i,
                   (unsigned long)(last.counter - first.counter),
                   (unsigned long)(last.ticks - first.ticks));
    }
    PRT_Printf("s11 mode=%s delay=%u missed=%lu events=%lu injected=%lu\n",
               S11_CVAL ? "CVAL" : "TVAL", (unsigned)S11_DELAY,
               (unsigned long)(last.missed - first.missed),
               (unsigned long)(last.events - first.events),
               (unsigned long)(last.injected - first.injected));
    for (;;) asm volatile("wfi");
}
