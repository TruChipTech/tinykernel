/* TinyKernel - x86 inline primitives (32 and 64 bit) */
#pragma once

#ifndef __ASSEMBLY__
#include <tk/compiler.h>
#include <tk/types.h>

#define ARCH_DEFAULT_STACK_SIZE 8192

#define X86_FLAGS_IF (1u << 9)

struct thread;

static inline void arch_enable_ints(void) {
    __asm__ volatile("sti");
}

static inline void arch_disable_ints(void) {
    __asm__ volatile("cli");
}

static inline bool arch_ints_disabled(void) {
    unsigned long flags;
    __asm__ volatile("pushf; pop %0" : "=r"(flags));
    return !(flags & X86_FLAGS_IF);
}

static inline void arch_idle(void) {
    __asm__ volatile("hlt");
}

static inline void arch_spinloop_pause(void) {
    __asm__ volatile("pause");
}

static inline uint arch_curr_cpu_num(void) {
    return 0;
}

/* uniprocessor: the current thread pointer is a plain global */
extern struct thread *x86_current_thread;

static inline struct thread *arch_get_current_thread(void) {
    return x86_current_thread;
}

static inline void arch_set_current_thread(struct thread *t) {
    x86_current_thread = t;
}

#endif
