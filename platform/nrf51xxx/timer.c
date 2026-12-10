/*
 * TinyKernel - nRF51 time base
 *
 * TIMER0 counts microseconds (16 MHz / 2^4) in 32-bit mode.  Compare
 * channel 0 clears the counter and raises the periodic kernel tick; channel
 * 1 is used to capture the counter for sub-tick time resolution.
 */
#include <platform.h>
#include <arch.h>
#include <kernel/timer.h>
#include <tk/reg.h>

#define TIMER0_BASE        0x40008000
#define TIMER0_IRQ         8
#define TASKS_START        REG32(TIMER0_BASE + 0x000)
#define TASKS_STOP         REG32(TIMER0_BASE + 0x004)
#define TASKS_CLEAR        REG32(TIMER0_BASE + 0x00c)
#define TASKS_CAPTURE1     REG32(TIMER0_BASE + 0x044)
#define EVENTS_COMPARE0    REG32(TIMER0_BASE + 0x140)
#define SHORTS             REG32(TIMER0_BASE + 0x200)
#define INTENSET           REG32(TIMER0_BASE + 0x304)
#define MODE               REG32(TIMER0_BASE + 0x504)
#define BITMODE            REG32(TIMER0_BASE + 0x508)
#define PRESCALER          REG32(TIMER0_BASE + 0x510)
#define CC0                REG32(TIMER0_BASE + 0x540)
#define CC1                REG32(TIMER0_BASE + 0x544)

#define US_PER_TICK (1000000u / NRF51_TICK_HZ)

static volatile uint64_t ticks;
static bool running;

void nrf51_timer_init(void);

tk_time_t platform_current_time(void) {
    if (unlikely(!running))
        return 0;

    bool were_disabled = arch_ints_disabled();
    arch_disable_ints();
    uint64_t t = ticks;
    TASKS_CAPTURE1 = 1;
    uint32_t us = CC1;
    if (EVENTS_COMPARE0) {
        /* the counter wrapped but the tick has not been counted yet */
        TASKS_CAPTURE1 = 1;
        us = CC1;
        t++;
    }
    if (!were_disabled)
        arch_enable_ints();

    return (t * US_PER_TICK + us) * 1000u;
}

/* periodic tick: explicit deadlines are not needed */
void platform_timer_set_oneshot(tk_time_t deadline) {
}

void platform_timer_cancel(void) {
}

static void timer_irq(void *arg) {
    EVENTS_COMPARE0 = 0;
    ticks++;
    tk_timer_tick();
}

void nrf51_timer_init(void) {
    TASKS_STOP = 1;
    MODE = 0;      /* timer */
    BITMODE = 3;   /* 32 bit */
    PRESCALER = 4; /* 1 MHz */
    CC0 = US_PER_TICK;
    SHORTS = 1;    /* compare 0 clears the counter */
    EVENTS_COMPARE0 = 0;
    INTENSET = 1u << 16;
    TASKS_CLEAR = 1;
    register_int_handler(TIMER0_IRQ, timer_irq, NULL);
    unmask_interrupt(TIMER0_IRQ);
    TASKS_START = 1;
    running = true;
}
