/*
 * TinyKernel - MIPS CP0 Count/Compare timer
 *
 * Count is a free running 32-bit counter and Compare raises the timer
 * interrupt when they match, which gives a one-shot timer (tickless idle).
 * Count wraps every few tens of seconds, so it is extended to 64 bits in
 * software; a keep-alive interrupt makes sure no wrap is ever missed.
 */
#include <arch.h>
#include <arch/mips.h>
#include <kernel/timer.h>
#include <tk/debug.h>
#include <platform.h>

#define KEEPALIVE_TICKS 0x40000000u /* a quarter of the wrap period */

static uint32_t count_hz;
static uint32_t min_delta;
static uint32_t last_count;
static uint64_t ticks64;
static bool armed;

static inline uint32_t irq_save(void) {
    uint32_t status;
    __asm__ volatile("di %0\n\tehb" : "=r"(status));
    return status;
}

static inline void irq_restore(uint32_t status) {
    if (status & MIPS_STATUS_IE)
        __asm__ volatile("ei\n\tehb");
}

/*
 * Cause.TI and the timer's interrupt line are one signal on hardware.  QEMU
 * keeps them as two bits that it updates from two host threads without a
 * common lock: when the guest reads Count at the very moment Compare
 * expires, TI can end up set with the interrupt line clear, and no
 * interrupt arrives until Count wraps around to Compare again (tens of
 * seconds).  Detect that state after reading Count.
 */
static inline bool timer_irq_lost(void) {
    uint32_t cause = mips_c0_read(MIPS_C0_CAUSE);
    return (cause & MIPS_CAUSE_TI) && !(cause & MIPS_CAUSE_IP(MIPS_IRQ_TIMER));
}

/*
 * Interrupt after 'delta' counts.  Writing Compare also clears a pending
 * timer interrupt.  Interrupts must be off.
 */
static void program(uint32_t delta) {
    for (;;) {
        if (delta < min_delta)
            delta = min_delta;
        uint32_t cmp = mips_c0_read(MIPS_C0_COUNT) + delta;
        mips_c0_write(MIPS_C0_COMPARE, cmp);
        /* still in the future: it will fire */
        if ((int32_t)(cmp - mips_c0_read(MIPS_C0_COUNT)) > 0)
            return;
        /* Count hit the value in the meantime: the interrupt is pending */
        uint32_t cause = mips_c0_read(MIPS_C0_CAUSE);
        if ((cause & MIPS_CAUSE_TI) && (cause & MIPS_CAUSE_IP(MIPS_IRQ_TIMER)))
            return;
        /* Count was already past the value when Compare was written (or the
         * interrupt got lost, see above): retry with more headroom */
        delta *= 2;
    }
}

static uint64_t read_ticks(void) {
    uint32_t state = irq_save();
    uint32_t now = mips_c0_read(MIPS_C0_COUNT);
    if (unlikely(timer_irq_lost()))
        program(0); /* fire again right away */
    ticks64 += (uint32_t)(now - last_count);
    last_count = now;
    uint64_t t = ticks64;
    irq_restore(state);
    return t;
}

tk_time_t platform_current_time(void) {
    return tk_ticks_to_ns(read_ticks(), count_hz);
}

/* called with interrupts disabled */
void platform_timer_set_oneshot(tk_time_t deadline) {
    uint64_t target = tk_ns_to_ticks(deadline, count_hz) + 1; /* never early */
    uint64_t now = read_ticks();
    uint64_t delta = (target > now) ? target - now : 0;

    /* far deadlines get an early tick; the kernel then simply re-arms */
    if (delta > KEEPALIVE_TICKS)
        delta = KEEPALIVE_TICKS;
    armed = true;
    program((uint32_t)delta);
}

void platform_timer_cancel(void) {
    uint32_t state = irq_save();
    armed = false;
    program(KEEPALIVE_TICKS);
    irq_restore(state);
}

void mips_timer_irq(void) {
    bool was_armed = armed;

    read_ticks();
    armed = false;
    program(KEEPALIVE_TICKS); /* acknowledges the interrupt */
    if (was_armed)
        tk_timer_tick();
}

uint32_t mips_timer_rate(void) {
    return count_hz;
}

void mips_timer_init(uint32_t hz) {
    count_hz = hz;
    min_delta = hz / 50000; /* 20 us */
    last_count = mips_c0_read(MIPS_C0_COUNT);
    ticks64 = 0;
    armed = false;
    program(KEEPALIVE_TICKS);
}
