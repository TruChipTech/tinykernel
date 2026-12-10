/*
 * TinyKernel - ARM generic timer driver (arm and arm64)
 *
 * Uses the virtual timer: a free running 64-bit counter plus a per-cpu
 * compare register, which is exactly what a tickless kernel wants.
 */
#include <dev/timer/arm_generic.h>
#include <kernel/timer.h>
#include <tk/debug.h>
#include <platform.h>

#if ARCH_ARM64
#include <arch/arch_ops.h>
static inline uint64_t read_cntvct(void) { return ARM64_READ_SYSREG(cntvct_el0); }
static inline uint32_t read_cntfrq(void) { return (uint32_t)ARM64_READ_SYSREG(cntfrq_el0); }
static inline void write_cntv_cval(uint64_t v) { ARM64_WRITE_SYSREG(cntv_cval_el0, v); }
static inline void write_cntv_ctl(uint32_t v) { ARM64_WRITE_SYSREG(cntv_ctl_el0, v); }
#else
static inline uint64_t read_cntvct(void) {
    uint32_t lo, hi;
    __asm__ volatile("mrrc p15, 1, %0, %1, c14" : "=r"(lo), "=r"(hi));
    return ((uint64_t)hi << 32) | lo;
}
static inline uint32_t read_cntfrq(void) {
    uint32_t v;
    __asm__ volatile("mrc p15, 0, %0, c14, c0, 0" : "=r"(v));
    return v;
}
static inline void write_cntv_cval(uint64_t v) {
    uint32_t lo = (uint32_t)v, hi = (uint32_t)(v >> 32);
    __asm__ volatile("mcrr p15, 3, %0, %1, c14" :: "r"(lo), "r"(hi));
}
static inline void write_cntv_ctl(uint32_t v) {
    __asm__ volatile("mcr p15, 0, %0, c14, c3, 1" :: "r"(v));
    __asm__ volatile("isb");
}
#endif

#define CTL_ENABLE  1u
#define CTL_IMASK   2u

static uint32_t timer_freq;
static unsigned int timer_irq;
static uint64_t boot_ticks;

tk_time_t platform_current_time(void) {
    return tk_ticks_to_ns(read_cntvct() - boot_ticks, timer_freq);
}

void platform_timer_set_oneshot(tk_time_t deadline) {
    /* round up so we never fire early */
    write_cntv_cval(boot_ticks + tk_ns_to_ticks(deadline, timer_freq) + 1);
    write_cntv_ctl(CTL_ENABLE);
}

void platform_timer_cancel(void) {
    write_cntv_ctl(0);
}

static void timer_irq_handler(void *arg) {
    /* level triggered: silence it; the tick re-arms if anything is pending */
    write_cntv_ctl(0);
    tk_timer_tick();
}

void arm_generic_timer_init_percpu(void) {
    write_cntv_ctl(0);
    unmask_interrupt(timer_irq);
}

void arm_generic_timer_init(unsigned int irq, uint32_t freq_override) {
    timer_freq = freq_override ? freq_override : read_cntfrq();
    if (timer_freq == 0)
        panic("arm generic timer: CNTFRQ is not programmed\n");
    timer_irq = irq;
    boot_ticks = read_cntvct();
    register_int_handler(irq, timer_irq_handler, NULL);
    arm_generic_timer_init_percpu();
}
