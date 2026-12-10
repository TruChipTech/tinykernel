/* TinyKernel - MIPS inline primitives */
#pragma once

#include <arch/mips.h>

#define ARCH_DEFAULT_STACK_SIZE 4096

#ifndef __ASSEMBLY__
#include <tk/compiler.h>
#include <tk/types.h>

struct thread;

static inline void arch_enable_ints(void) {
    __asm__ volatile("ei\n\tehb");
}

static inline void arch_disable_ints(void) {
    __asm__ volatile("di\n\tehb");
}

static inline bool arch_ints_disabled(void) {
    /* enabled only with IE set and neither EXL nor ERL */
    return (mips_c0_read(MIPS_C0_STATUS) & (MIPS_STATUS_IE | MIPS_STATUS_EXL | MIPS_STATUS_ERL)) !=
           MIPS_STATUS_IE;
}

static inline void arch_idle(void) {
    __asm__ volatile("wait");
}

static inline void arch_spinloop_pause(void) {
    __asm__ volatile("ssnop");
}

static inline uint arch_curr_cpu_num(void) {
    return 0;
}

/* uniprocessor: a plain global */
extern struct thread *mips_current_thread;

static inline struct thread *arch_get_current_thread(void) {
    return mips_current_thread;
}

static inline void arch_set_current_thread(struct thread *t) {
    mips_current_thread = t;
}

#endif
