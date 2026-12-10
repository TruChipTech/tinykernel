/*
 * TinyKernel - RISC-V timer
 *
 * Machine mode:    CLINT mtime / per-hart mtimecmp
 * Supervisor mode: rdtime / SBI set_timer
 * Both give a free running 64-bit counter and a per-hart compare value, so
 * the timer is a true one-shot and the kernel is tickless when idle.
 */
#include <arch.h>
#include <arch/riscv.h>
#include <kernel/timer.h>
#include <tk/debug.h>
#include <tk/reg.h>
#include <platform.h>

#define CLINT_MTIMECMP(hart) (0x4000 + 8 * (hart))
#define CLINT_MTIME          0xbff8

static uintptr_t clint;
static uint32_t timebase;
static uint64_t boot_ticks;

static inline uint64_t read_ticks(void) {
#if RISCV_S_MODE
#if __riscv_xlen == 64
    return riscv_csr_read(time);
#else
    uint32_t hi, lo;
    do { /* retry if the low half wrapped between the two reads */
        hi = (uint32_t)riscv_csr_read(timeh);
        lo = (uint32_t)riscv_csr_read(time);
    } while (hi != (uint32_t)riscv_csr_read(timeh));
    return ((uint64_t)hi << 32) | lo;
#endif
#else
#if __riscv_xlen == 64
    return REG64(clint + CLINT_MTIME);
#else
    uint32_t hi, lo;
    do {
        hi = REG32(clint + CLINT_MTIME + 4);
        lo = REG32(clint + CLINT_MTIME);
    } while (hi != REG32(clint + CLINT_MTIME + 4));
    return ((uint64_t)hi << 32) | lo;
#endif
#endif
}

tk_time_t platform_current_time(void) {
    return tk_ticks_to_ns(read_ticks() - boot_ticks, timebase);
}

/* always called with interrupts disabled, so the hart can not change under us */
void platform_timer_set_oneshot(tk_time_t deadline) {
    uint64_t ticks = boot_ticks + tk_ns_to_ticks(deadline, timebase) + 1; /* never early */
#if RISCV_S_MODE
    sbi_set_timer(ticks); /* also clears a pending timer interrupt */
#else
    uintptr_t cmp = clint + CLINT_MTIMECMP(riscv_percpu[arch_curr_cpu_num()].hart);
#if __riscv_xlen == 64
    REG64(cmp) = ticks;
#else
    REG32(cmp) = 0xffffffff; /* no spurious match while the halves are inconsistent */
    REG32(cmp + 4) = (uint32_t)(ticks >> 32);
    REG32(cmp) = (uint32_t)ticks;
#endif
#endif
    riscv_csr_set(RISCV_CSR_XIE, RISCV_XIE_TIMER);
}

void platform_timer_cancel(void) {
    riscv_csr_clear(RISCV_CSR_XIE, RISCV_XIE_TIMER);
}

void riscv_timer_irq(void) {
    /* the interrupt is level triggered: gate it until the next deadline is set */
    riscv_csr_clear(RISCV_CSR_XIE, RISCV_XIE_TIMER);
    tk_timer_tick();
}

void riscv_timer_init(uintptr_t clint_base, uint32_t timebase_hz) {
    clint = clint_base;
    timebase = timebase_hz;
    boot_ticks = read_ticks();
    riscv_mp_init(clint_base);
}
