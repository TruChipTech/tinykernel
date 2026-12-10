/* TinyKernel - ARMv7-A inline primitives */
#pragma once

#ifndef __ASSEMBLY__
#include <tk/compiler.h>
#include <tk/types.h>

#define ARCH_DEFAULT_STACK_SIZE 4096

/* coprocessor 15 access: ARM_READ_CP15(0, c0, c0, 5) reads MPIDR */
#define ARM_READ_CP15(op1, crn, crm, op2) ({ uint32_t _v; \
    __asm__ volatile("mrc p15, " #op1 ", %0, " #crn ", " #crm ", " #op2 : "=r"(_v)); _v; })
#define ARM_WRITE_CP15(op1, crn, crm, op2, val) \
    do { uint32_t _v = (val); \
         __asm__ volatile("mcr p15, " #op1 ", %0, " #crn ", " #crm ", " #op2 :: "r"(_v)); \
         __asm__ volatile("isb"); } while (0)

struct thread;

static inline void arch_enable_ints(void) {
    __asm__ volatile("cpsie i");
}

static inline void arch_disable_ints(void) {
    __asm__ volatile("cpsid i");
}

static inline bool arch_ints_disabled(void) {
    uint32_t cpsr;
    __asm__ volatile("mrs %0, cpsr" : "=r"(cpsr));
    return (cpsr & (1 << 7)) != 0;
}

static inline void arch_idle(void) {
    __asm__ volatile("wfi");
}

static inline void arch_spinloop_pause(void) {
    __asm__ volatile("yield");
}

static inline uint arch_curr_cpu_num(void) {
#if WITH_SMP
    return (ARM_READ_CP15(0, c0, c0, 5) & 0xff) % SMP_MAX_CPUS; /* MPIDR.Aff0 */
#else
    return 0;
#endif
}

/* the current thread pointer lives in TPIDRPRW (PL1 only thread id register) */
static inline struct thread *arch_get_current_thread(void) {
    return (struct thread *)ARM_READ_CP15(0, c13, c0, 4);
}

static inline void arch_set_current_thread(struct thread *t) {
    __asm__ volatile("mcr p15, 0, %0, c13, c0, 4" :: "r"(t));
}

#endif
