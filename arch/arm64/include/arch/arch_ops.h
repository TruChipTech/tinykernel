/* TinyKernel - arm64 inline primitives */
#pragma once

#ifndef __ASSEMBLY__
#include <tk/compiler.h>
#include <tk/types.h>

#define ARCH_DEFAULT_STACK_SIZE 8192

#define ARM64_READ_SYSREG(reg) ({ uint64_t _v; __asm__ volatile("mrs %0, " #reg : "=r"(_v)); _v; })
#define ARM64_WRITE_SYSREG(reg, val) \
    do { uint64_t _v = (val); __asm__ volatile("msr " #reg ", %0" :: "r"(_v)); __asm__ volatile("isb"); } while (0)

struct thread;

static inline void arch_enable_ints(void) {
    __asm__ volatile("msr daifclr, #2");
}

static inline void arch_disable_ints(void) {
    __asm__ volatile("msr daifset, #2");
}

static inline bool arch_ints_disabled(void) {
    return (ARM64_READ_SYSREG(daif) & (1 << 7)) != 0;
}

static inline void arch_idle(void) {
    __asm__ volatile("wfi");
}

static inline void arch_spinloop_pause(void) {
    __asm__ volatile("yield");
}

static inline uint arch_curr_cpu_num(void) {
#if WITH_SMP
    uint64_t mpidr = ARM64_READ_SYSREG(mpidr_el1);
    return (uint)((mpidr & 0xff) | ((mpidr >> 5) & 0x18)) % SMP_MAX_CPUS;
#else
    return 0;
#endif
}

/* the current thread pointer lives in TPIDR_EL1 */
static inline struct thread *arch_get_current_thread(void) {
    return (struct thread *)ARM64_READ_SYSREG(tpidr_el1);
}

static inline void arch_set_current_thread(struct thread *t) {
    __asm__ volatile("msr tpidr_el1, %0" :: "r"(t));
}

#endif
