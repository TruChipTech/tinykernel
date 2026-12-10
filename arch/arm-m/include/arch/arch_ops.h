/* TinyKernel - ARM Cortex-M inline primitives */
#pragma once

#ifndef __ASSEMBLY__
#include <tk/compiler.h>
#include <tk/types.h>

/*
 * Single stack model: exceptions run on the stack of whatever thread they
 * interrupt, so every thread stack must have room for the deepest interrupt
 * path (exception frame + handler + timer callbacks, roughly 400 bytes) on
 * top of the thread's own needs.  Targets may override DEFAULT_STACK_SIZE.
 */
#define ARCH_DEFAULT_STACK_SIZE 2048

struct thread;
extern struct thread *_arm_m_current_thread;

/* interrupts are masked with PRIMASK */
static inline void arch_enable_ints(void) {
    __asm__ volatile("cpsie i");
}

static inline void arch_disable_ints(void) {
    __asm__ volatile("cpsid i");
}

static inline bool arch_ints_disabled(void) {
    uint32_t primask;
    __asm__ volatile("mrs %0, primask" : "=r"(primask));
    return primask & 1;
}

static inline void arch_idle(void) {
    __asm__ volatile("wfi");
}

static inline void arch_spinloop_pause(void) {
}

static inline uint arch_curr_cpu_num(void) {
    return 0;
}

static inline struct thread *arch_get_current_thread(void) {
    return _arm_m_current_thread;
}

static inline void arch_set_current_thread(struct thread *t) {
    _arm_m_current_thread = t;
}

#endif
