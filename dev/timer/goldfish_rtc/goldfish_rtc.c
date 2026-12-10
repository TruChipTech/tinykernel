/* TinyKernel - Goldfish RTC used as the system timer */
#include <dev/timer/goldfish_rtc.h>
#include <kernel/spinlock.h>
#include <kernel/timer.h>
#include <tk/reg.h>
#include <platform.h>

#define RTC_TIME_LOW        0x00 /* reading it latches TIME_HIGH */
#define RTC_TIME_HIGH       0x04
#define RTC_ALARM_LOW       0x08 /* writing it arms the alarm */
#define RTC_ALARM_HIGH      0x0c
#define RTC_IRQ_ENABLED     0x10
#define RTC_CLEAR_ALARM     0x14
#define RTC_ALARM_STATUS    0x18
#define RTC_CLEAR_INTERRUPT 0x1c

static uintptr_t rtc_base;
static uint64_t boot_ns;
static uint64_t last_ns;
static spin_lock_t rtc_lock = SPIN_LOCK_INITIAL_VALUE;

static uint64_t read_ns(void) {
    uint32_t lo = REG32(rtc_base + RTC_TIME_LOW);
    uint32_t hi = REG32(rtc_base + RTC_TIME_HIGH);
    return ((uint64_t)hi << 32) | lo;
}

tk_time_t platform_current_time(void) {
    spin_lock_saved_state_t state;

    /* the low/high pair must not be torn by an interrupt reading the clock */
    spin_lock_irqsave(&rtc_lock, state);
    uint64_t now = read_ns() - boot_ns;
    /* the counter follows the host's wall clock, which may be stepped back */
    if ((int64_t)(now - last_ns) > 0)
        last_ns = now;
    else
        now = last_ns;
    spin_unlock_irqrestore(&rtc_lock, state);
    return now;
}

/* always called with interrupts disabled */
void platform_timer_set_oneshot(tk_time_t deadline) {
    uint64_t alarm = boot_ns + deadline + 1; /* never early */

    REG32(rtc_base + RTC_CLEAR_INTERRUPT) = 1;
    REG32(rtc_base + RTC_ALARM_HIGH) = (uint32_t)(alarm >> 32);
    REG32(rtc_base + RTC_ALARM_LOW) = (uint32_t)alarm; /* fires at once if already past */
    REG32(rtc_base + RTC_IRQ_ENABLED) = 1;
}

void platform_timer_cancel(void) {
    REG32(rtc_base + RTC_IRQ_ENABLED) = 0;
    REG32(rtc_base + RTC_CLEAR_ALARM) = 1;
    REG32(rtc_base + RTC_CLEAR_INTERRUPT) = 1;
}

static void goldfish_rtc_irq(void *arg) {
    REG32(rtc_base + RTC_CLEAR_INTERRUPT) = 1;
    tk_timer_tick();
}

void goldfish_rtc_init(uintptr_t base, unsigned int irq) {
    rtc_base = base;
    REG32(rtc_base + RTC_IRQ_ENABLED) = 0;
    REG32(rtc_base + RTC_CLEAR_ALARM) = 1;
    REG32(rtc_base + RTC_CLEAR_INTERRUPT) = 1;
    boot_ns = read_ns();
    register_int_handler(irq, goldfish_rtc_irq, NULL);
    unmask_interrupt(irq);
}
