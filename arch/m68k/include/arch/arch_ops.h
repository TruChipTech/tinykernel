/* TinyKernel - m68k inline primitives */
#pragma once

#include <arch/m68k.h>

#define ARCH_DEFAULT_STACK_SIZE 4096

#ifndef __ASSEMBLY__
#include <tk/compiler.h>
#include <tk/types.h>

struct thread;

/*
 * "Interrupts disabled" is priority level 7 in the status register, enabled
 * is level 0; the kernel does not use the levels in between.
 */
static inline uint16_t m68k_get_sr(void) {
    uint16_t sr;
    __asm__ volatile("move.w %%sr, %0" : "=d"(sr));
    return sr;
}

static inline void arch_enable_ints(void) {
    __asm__ volatile("andi.w #0xf8ff, %%sr" ::: "cc");
}

static inline void arch_disable_ints(void) {
    __asm__ volatile("ori.w #0x0700, %%sr" ::: "cc");
}

static inline bool arch_ints_disabled(void) {
    return (m68k_get_sr() & M68K_SR_IPL_MASK) != 0;
}

/* STOP loads the status register (supervisor, level 0) and waits for an interrupt */
static inline void arch_idle(void) {
    __asm__ volatile("stop #0x2000" ::: "cc");
}

static inline void arch_spinloop_pause(void) {
    __asm__ volatile("nop");
}

static inline uint arch_curr_cpu_num(void) {
    return 0;
}

extern struct thread *m68k_current_thread;

static inline struct thread *arch_get_current_thread(void) {
    return m68k_current_thread;
}

static inline void arch_set_current_thread(struct thread *t) {
    m68k_current_thread = t;
}

#endif
