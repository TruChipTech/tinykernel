/*
 * TinyKernel - PC timekeeping
 *
 * Time base:  the cpu's time stamp counter, calibrated once at boot against
 *             PIT channel 2.  Reading it is a single instruction, monotonic
 *             and needs no locking.
 * Event timer: the local APIC timer in one-shot mode (tickless), calibrated
 *             in the same PIT window.
 * Fallbacks:  without a local APIC the PIT interrupts periodically at
 *             1 kHz; without a TSC time is counted in those ticks.
 */
#include <platform.h>
#include <platform/pc.h>
#include <arch/x86.h>
#include <arch.h>
#include <kernel/timer.h>
#include <tk/debug.h>

#define PIT_HZ          1193182u
#define PIT_CH0         0x40
#define PIT_CH2         0x42
#define PIT_CMD         0x43
#define PIT_GATE_PORT   0x61

#define LAPIC_LVT_TIMER 0x320
#define LAPIC_TIMER_ICR 0x380
#define LAPIC_TIMER_CCR 0x390
#define LAPIC_TIMER_DCR 0x3e0

#define TICK_HZ         1000u

static bool have_tsc, have_lapic_timer;
static uint64_t boot_tsc;
static uint32_t tsc_khz;
static uint32_t lapic_hz;          /* after the divide-by-16 prescaler */
static volatile uint64_t pit_ticks;

tk_time_t platform_current_time(void) {
    if (likely(have_tsc)) {
        uint64_t t = x86_rdtsc() - boot_tsc;
        /* split to avoid overflow: exact to 1 kHz of counter frequency */
        return (t / tsc_khz) * 1000000ULL + ((t % tsc_khz) * 1000000ULL) / tsc_khz;
    }
    /* tick resolution only; 64-bit read must not tear against the interrupt */
    bool were_disabled = arch_ints_disabled();
    arch_disable_ints();
    uint64_t ticks = pit_ticks;
    if (!were_disabled)
        arch_enable_ints();
    return ticks * (1000000000ULL / TICK_HZ);
}

void platform_timer_set_oneshot(tk_time_t deadline) {
    if (!have_lapic_timer)
        return; /* the periodic tick drives tk_timer_tick() */

    tk_time_t now = platform_current_time();
    uint64_t delta = (deadline > now) ? deadline - now : 0;
    /* the counter is 32 bit: for far deadlines wake early, the kernel re-arms */
    if (delta > 1000000000ULL)
        delta = 1000000000ULL;
    uint64_t count = (delta * lapic_hz) / 1000000000ULL + 1;
    if (count > 0xffffffffULL)
        count = 0xffffffffULL;
    lapic_write(LAPIC_LVT_TIMER, INT_APIC_TIMER + 32); /* one-shot, unmasked */
    lapic_write(LAPIC_TIMER_ICR, (uint32_t)count);
}

void platform_timer_cancel(void) {
    if (have_lapic_timer)
        lapic_write(LAPIC_TIMER_ICR, 0);
}

static void lapic_timer_irq(void *arg) {
    tk_timer_tick();
}

static void pit_irq(void *arg) {
    pit_ticks++;
    tk_timer_tick();
}

/*
 * Let PIT channel 2 count down 'count' input clocks (gate high, speaker
 * off) and measure how far the TSC and the APIC timer get in that time.
 */
static void calibrate(uint16_t count, uint64_t *tsc_delta, uint32_t *lapic_delta) {
    outp(PIT_GATE_PORT, (uint8_t)((inp(PIT_GATE_PORT) & ~0x02) | 0x01));
    outp(PIT_CMD, 0xb0); /* channel 2, lobyte/hibyte, mode 0 (out goes high at terminal count) */
    outp(PIT_CH2, (uint8_t)count);
    outp(PIT_CH2, (uint8_t)(count >> 8)); /* counting starts now */

    if (have_lapic_timer)
        lapic_write(LAPIC_TIMER_ICR, 0xffffffff);
    uint64_t t0 = have_tsc ? x86_rdtsc() : 0;
    while (!(inp(PIT_GATE_PORT) & 0x20))
        ;
    uint64_t t1 = have_tsc ? x86_rdtsc() : 0;
    uint32_t ccr = have_lapic_timer ? lapic_read(LAPIC_TIMER_CCR) : 0;
    if (have_lapic_timer)
        lapic_write(LAPIC_TIMER_ICR, 0);

    *tsc_delta = t1 - t0;
    *lapic_delta = 0xffffffffu - ccr;
}

void pc_timer_init(void) {
    have_tsc = (x86_cpu_features() & X86_CPUID_FEAT_EDX_TSC) != 0;
    have_lapic_timer = pc_lapic_present();

    if (have_lapic_timer) {
        lapic_write(LAPIC_TIMER_DCR, 0x3);                       /* divide by 16 */
        lapic_write(LAPIC_LVT_TIMER, (1u << 16) | (INT_APIC_TIMER + 32)); /* masked while calibrating */
    }

    if (have_tsc || have_lapic_timer) {
        /* ~20 ms window; take the shortest of three runs (least disturbed) */
        const uint16_t count = 23864;
        uint64_t best_tsc = UINT64_MAX;
        uint32_t best_lapic = UINT32_MAX;
        for (int i = 0; i < 3; i++) {
            uint64_t td;
            uint32_t ld;
            calibrate(count, &td, &ld);
            if (td < best_tsc)
                best_tsc = td;
            if (ld < best_lapic)
                best_lapic = ld;
        }
        if (have_tsc) {
            tsc_khz = (uint32_t)((best_tsc * PIT_HZ) / count / 1000);
            if (tsc_khz == 0)
                have_tsc = false;
        }
        if (have_lapic_timer) {
            lapic_hz = (uint32_t)(((uint64_t)best_lapic * PIT_HZ) / count);
            if (lapic_hz == 0)
                have_lapic_timer = false;
        }
    }
    if (have_tsc)
        boot_tsc = x86_rdtsc();

    if (have_lapic_timer) {
        register_int_handler(INT_APIC_TIMER, lapic_timer_irq, NULL);
    } else {
        /* PIT channel 0, mode 2 (rate generator) */
        uint16_t divisor = (uint16_t)(PIT_HZ / TICK_HZ);
        outp(PIT_CMD, 0x34);
        outp(PIT_CH0, (uint8_t)divisor);
        outp(PIT_CH0, (uint8_t)(divisor >> 8));
        register_int_handler(INT_PIT, pit_irq, NULL);
        unmask_interrupt(INT_PIT);
    }
}

/* for the boot banner */
void pc_timer_describe(void);
void pc_timer_describe(void) {
    if (have_tsc)
        dprintf(INFO, "timer: tsc %u.%03u MHz", tsc_khz / 1000, tsc_khz % 1000);
    else
        dprintf(INFO, "timer: no tsc, %u Hz tick resolution", TICK_HZ);
    if (have_lapic_timer)
        dprintf(INFO, ", local apic one-shot (%u Hz)\n", lapic_hz);
    else
        dprintf(INFO, ", pit periodic %u Hz\n", TICK_HZ);
}
