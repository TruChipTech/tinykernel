/* TinyKernel - RISC-V inline primitives */
#pragma once

#include <arch/riscv.h>

#if __riscv_xlen == 64
#define ARCH_DEFAULT_STACK_SIZE 8192
#else
#define ARCH_DEFAULT_STACK_SIZE 4096
#endif

#ifndef __ASSEMBLY__
#include <tk/compiler.h>
#include <tk/types.h>

struct thread;

static inline void arch_enable_ints(void) {
    riscv_csr_set(RISCV_CSR_XSTATUS, RISCV_XSTATUS_IE);
}

static inline void arch_disable_ints(void) {
    riscv_csr_clear(RISCV_CSR_XSTATUS, RISCV_XSTATUS_IE);
}

static inline bool arch_ints_disabled(void) {
    return !(riscv_csr_read(RISCV_CSR_XSTATUS) & RISCV_XSTATUS_IE);
}

static inline void arch_idle(void) {
    __asm__ volatile("wfi");
}

static inline void arch_spinloop_pause(void) {
    __asm__ volatile(".4byte 0x0100000f"); /* pause (Zihintpause), a no-op on older cores */
}

/* the cpu number lives in the (otherwise unused) scratch CSR of each hart */
static inline uint arch_curr_cpu_num(void) {
#if WITH_SMP
    return (uint)riscv_csr_read(RISCV_CSR_XSCRATCH);
#else
    return 0;
#endif
}

/* the current thread pointer lives in tp */
static inline struct thread *arch_get_current_thread(void) {
    register struct thread *t __asm__("tp");
    return t;
}

static inline void arch_set_current_thread(struct thread *t) {
    __asm__ volatile("mv tp, %0" :: "r"(t));
}

#endif
