/*
 * TinyKernel - platform interface.  See docs/porting.md.
 */
#pragma once

#include <tk/compiler.h>
#include <tk/types.h>

/* ---- lifecycle ---- */
void platform_early_init(void);   /* boot cpu, no heap: bring up uart, intc, timer */
void platform_init(void);         /* init thread: everything else (start secondary cpus...) */

typedef enum {
    HALT_ACTION_HALT = 0,     /* spin forever */
    HALT_ACTION_REBOOT,
    HALT_ACTION_SHUTDOWN,     /* power off (exits QEMU where possible) */
} platform_halt_action;

typedef enum {
    HALT_REASON_UNKNOWN = 0,
    HALT_REASON_SW_RESET,
    HALT_REASON_SW_PANIC,
    HALT_REASON_TEST_PASS,
    HALT_REASON_TEST_FAIL,
} platform_halt_reason;

void platform_halt(platform_halt_action action, platform_halt_reason reason) __NO_RETURN;

/* ---- debug console ---- */
void platform_dputc(char c);                 /* polled, usable in any context */
int platform_dgetc(char *c);                 /* polled, non-blocking; -1 if none (panic shell) */

/* ---- time ---- */
tk_time_t platform_current_time(void);       /* monotonic ns since boot */
/*
 * Program the per-cpu timer to call tk_timer_tick() at or shortly after the
 * absolute time 'deadline'.  Platforms with a fixed periodic tick may make
 * these no-ops and simply call tk_timer_tick() from every tick.
 */
void platform_timer_set_oneshot(tk_time_t deadline);
void platform_timer_cancel(void);

/* ---- interrupts ---- */
typedef void (*int_handler)(void *arg);
void register_int_handler(unsigned int vector, int_handler handler, void *arg);
status_t mask_interrupt(unsigned int vector);
status_t unmask_interrupt(unsigned int vector);

/* helpers: overflow-free conversions between timer ticks and ns */
static inline uint64_t tk_ticks_to_ns(uint64_t ticks, uint32_t hz) {
    return (ticks / hz) * 1000000000ULL + ((ticks % hz) * 1000000000ULL) / hz;
}
static inline uint64_t tk_ns_to_ticks(uint64_t ns, uint32_t hz) {
    return (ns / 1000000000ULL) * hz + ((ns % 1000000000ULL) * hz) / 1000000000ULL;
}
