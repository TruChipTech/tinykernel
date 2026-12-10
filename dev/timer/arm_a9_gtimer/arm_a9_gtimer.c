/*
 * TinyKernel - Cortex-A9 MPCore global timer driver
 *
 * A shared free running 64-bit counter with a comparator per cpu: used as
 * both the time base and the tickless one-shot timer.
 */
#include <dev/timer/arm_a9_gtimer.h>
#include <kernel/timer.h>
#include <tk/debug.h>
#include <tk/reg.h>
#include <platform.h>

#define GT_COUNTER_LO   0x00
#define GT_COUNTER_HI   0x04
#define GT_CONTROL      0x08
#define GT_INTSTATUS    0x0c
#define GT_COMPARE_LO   0x10
#define GT_COMPARE_HI   0x14

#define CTL_TIMER_EN    (1 << 0)   /* shared by all cpus */
#define CTL_COMP_EN     (1 << 1)   /* the rest is banked per cpu */
#define CTL_IRQ_EN      (1 << 2)

static uintptr_t gt_base;
static uint32_t gt_hz;
static unsigned int gt_irq;

static uint64_t read_counter(void) {
    uint32_t hi, lo, hi2;
    do {
        hi = REG32(gt_base + GT_COUNTER_HI);
        lo = REG32(gt_base + GT_COUNTER_LO);
        hi2 = REG32(gt_base + GT_COUNTER_HI);
    } while (hi != hi2);
    return ((uint64_t)hi << 32) | lo;
}

tk_time_t platform_current_time(void) {
    return tk_ticks_to_ns(read_counter(), gt_hz);
}

void platform_timer_set_oneshot(tk_time_t deadline) {
    uint64_t cmp = tk_ns_to_ticks(deadline, gt_hz) + 1; /* round up: never early */

    /* the comparator must be off while its two halves are updated */
    REG32(gt_base + GT_CONTROL) = CTL_TIMER_EN;
    REG32(gt_base + GT_COMPARE_LO) = (uint32_t)cmp;
    REG32(gt_base + GT_COMPARE_HI) = (uint32_t)(cmp >> 32);
    REG32(gt_base + GT_INTSTATUS) = 1;
    REG32(gt_base + GT_CONTROL) = CTL_TIMER_EN | CTL_COMP_EN | CTL_IRQ_EN;
}

void platform_timer_cancel(void) {
    REG32(gt_base + GT_CONTROL) = CTL_TIMER_EN;
    REG32(gt_base + GT_INTSTATUS) = 1;
}

static void gtimer_irq(void *arg) {
    /* silence it; the tick re-arms if anything is pending */
    REG32(gt_base + GT_CONTROL) = CTL_TIMER_EN;
    REG32(gt_base + GT_INTSTATUS) = 1;
    tk_timer_tick();
}

void arm_a9_gtimer_init_percpu(void) {
    REG32(gt_base + GT_CONTROL) = CTL_TIMER_EN;
    REG32(gt_base + GT_INTSTATUS) = 1;
    unmask_interrupt(gt_irq);
}

void arm_a9_gtimer_init(uintptr_t base, unsigned int irq, uint32_t hz) {
    gt_base = base;
    gt_irq = irq;
    gt_hz = hz;

    /* restart the counter from zero, prescaler 1 */
    REG32(base + GT_CONTROL) = 0;
    REG32(base + GT_COUNTER_LO) = 0;
    REG32(base + GT_COUNTER_HI) = 0;
    register_int_handler(irq, gtimer_irq, NULL);
    arm_a9_gtimer_init_percpu();
}
