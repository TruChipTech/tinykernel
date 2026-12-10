/*
 * TinyKernel - SysTick time base
 *
 * SysTick is a 24-bit down counter, too short to program arbitrary
 * deadlines, so it runs as a fixed periodic tick (SYSTICK_HZ, 1 kHz by
 * default) and every tick calls tk_timer_tick().  Cortex-M targets are
 * therefore not tickless.  The time itself has sub-tick resolution: the
 * counter value is folded into platform_current_time().
 */
#include <arch/arm_m.h>
#include <arch.h>
#include <kernel/timer.h>
#include <tk/debug.h>
#include <platform.h>

#define NS_PER_TICK (1000000000u / SYSTICK_HZ)

static volatile uint64_t ticks;
static uint32_t reload;       /* cycles per tick - 1 */
static uint32_t ns_per_cycle; /* non zero if a cycle is a whole number of ns */

tk_time_t platform_current_time(void) {
    if (unlikely(!reload))
        return 0;

    bool were_disabled = arch_ints_disabled();
    arch_disable_ints();
    uint64_t t = ticks;
    uint32_t cvr = SYST_CVR;
    if (SCB_ICSR & ICSR_PENDSTSET) {
        /* the counter wrapped but the tick has not been counted yet */
        cvr = SYST_CVR;
        t++;
    }
    if (!were_disabled)
        arch_enable_ints();

    uint32_t elapsed = reload - cvr;
    uint32_t sub = ns_per_cycle ? elapsed * ns_per_cycle
                                : (uint32_t)(((uint64_t)elapsed * NS_PER_TICK) / (reload + 1));
    return t * NS_PER_TICK + sub;
}

/* the periodic tick makes explicit deadlines unnecessary */
void platform_timer_set_oneshot(tk_time_t deadline) {
}

void platform_timer_cancel(void) {
}

void arm_m_systick_irq(void) {
    ticks++;
    tk_timer_tick();
}

void arm_m_systick_init(uint32_t clock_hz) {
    uint32_t cycles = clock_hz / SYSTICK_HZ;
    ASSERT(cycles > 1 && cycles <= 0x1000000);
    ns_per_cycle = (1000000000u % clock_hz == 0) ? 1000000000u / clock_hz : 0;
    SYST_CSR = 0;
    SYST_RVR = cycles - 1;
    SYST_CVR = 0;
    reload = cycles - 1;
    SYST_CSR = 7; /* enable, interrupt, cpu clock */
}
