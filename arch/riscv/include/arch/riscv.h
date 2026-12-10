/* TinyKernel - RISC-V definitions shared by C and assembly */
#pragma once

/*
 * The kernel runs entirely in one privilege mode: machine mode (it is the
 * firmware) or supervisor mode (on top of an SBI firmware such as OpenSBI).
 * The "X" names below resolve to the m* or s* CSRs accordingly.
 */
#if RISCV_S_MODE
#define RISCV_CSR_XSTATUS   sstatus
#define RISCV_CSR_XIE       sie
#define RISCV_CSR_XIP       sip
#define RISCV_CSR_XTVEC     stvec
#define RISCV_CSR_XSCRATCH  sscratch
#define RISCV_CSR_XEPC      sepc
#define RISCV_CSR_XCAUSE    scause
#define RISCV_CSR_XTVAL     stval
#define RISCV_XRET          sret
#define RISCV_XSTATUS_IE    (1 << 1)
#define RISCV_IRQ_SOFT      1
#define RISCV_IRQ_TIMER     5
#define RISCV_IRQ_EXT       9
#else
#define RISCV_CSR_XSTATUS   mstatus
#define RISCV_CSR_XIE       mie
#define RISCV_CSR_XIP       mip
#define RISCV_CSR_XTVEC     mtvec
#define RISCV_CSR_XSCRATCH  mscratch
#define RISCV_CSR_XEPC      mepc
#define RISCV_CSR_XCAUSE    mcause
#define RISCV_CSR_XTVAL     mtval
#define RISCV_XRET          mret
#define RISCV_XSTATUS_IE    (1 << 3)
#define RISCV_IRQ_SOFT      3
#define RISCV_IRQ_TIMER     7
#define RISCV_IRQ_EXT       11
#endif

#define RISCV_XIE_SOFT      (1 << RISCV_IRQ_SOFT)
#define RISCV_XIE_TIMER     (1 << RISCV_IRQ_TIMER)
#define RISCV_XIE_EXT       (1 << RISCV_IRQ_EXT)

/* highest hart id the secondary bring-up code will try */
#ifndef RISCV_MAX_HARTS
#define RISCV_MAX_HARTS 8
#endif

#ifndef RISCV_BOOT_STACK_SIZE
#define RISCV_BOOT_STACK_SIZE 4096
#endif

#if __riscv_xlen == 64
#define REGBYTES 8
#else
#define REGBYTES 4
#endif

/* trap frame: x1..x31 at slots 0..30, then epc, status, cause, tval, pad */
#define RISCV_IFRAME_EPC    31
#define RISCV_IFRAME_STATUS 32
#define RISCV_IFRAME_CAUSE  33
#define RISCV_IFRAME_TVAL   34
#define RISCV_IFRAME_SLOTS  36

#ifndef __ASSEMBLY__
#include <tk/types.h>

#define __RISCV_STR(x) #x
#define _RISCV_STR(x) __RISCV_STR(x)

#define riscv_csr_read(csr) ({ \
    unsigned long _v; \
    __asm__ volatile("csrr %0, " _RISCV_STR(csr) : "=r"(_v)); \
    _v; })
#define riscv_csr_write(csr, val) \
    do { unsigned long _v = (unsigned long)(val); __asm__ volatile("csrw " _RISCV_STR(csr) ", %0" :: "r"(_v)); } while (0)
#define riscv_csr_set(csr, bits) \
    do { unsigned long _v = (unsigned long)(bits); __asm__ volatile("csrs " _RISCV_STR(csr) ", %0" :: "r"(_v)); } while (0)
#define riscv_csr_clear(csr, bits) \
    do { unsigned long _v = (unsigned long)(bits); __asm__ volatile("csrc " _RISCV_STR(csr) ", %0" :: "r"(_v)); } while (0)

struct riscv_iframe {
    unsigned long ra, sp, gp, tp;
    unsigned long t0, t1, t2;
    unsigned long s0, s1;
    unsigned long a0, a1, a2, a3, a4, a5, a6, a7;
    unsigned long s2, s3, s4, s5, s6, s7, s8, s9, s10, s11;
    unsigned long t3, t4, t5, t6;
    unsigned long epc, status, cause, tval;
    unsigned long pad;
};

/* per cpu data; cpu numbers are dense (0 = boot hart), hart ids need not be */
struct riscv_percpu {
    unsigned int hart;
    volatile unsigned int ipi_pending;
};
extern struct riscv_percpu riscv_percpu[];
extern unsigned long riscv_boot_hart;

void riscv_trap(struct riscv_iframe *frame);
void riscv_context_switch(vaddr_t *old_sp, vaddr_t new_sp);
void riscv_secondary_entry(unsigned long cpu, unsigned long hart);
void riscv_secondary_start(void);

/* ---- services for platforms ---- */
/* clint_base is ignored in supervisor mode (SBI timer + rdtime are used) */
void riscv_timer_init(uintptr_t clint_base, uint32_t timebase_hz);
void riscv_timer_irq(void);
void riscv_mp_init(uintptr_t clint_base);
void riscv_software_irq(void);
/* release/start the other harts; call from platform_init() */
void riscv_start_secondary_cpus(void);
/* provided by the platform: external interrupt dispatch (the PLIC driver) */
void platform_irq(void *frame);
/* provided by the platform: per-cpu interrupt controller setup on secondaries */
void platform_secondary_cpu_init(uint cpu);

/* ---- SBI (supervisor mode only) ---- */
struct sbiret {
    long error;
    long value;
};
struct sbiret sbi_call(unsigned long ext, unsigned long fid, unsigned long a0, unsigned long a1,
                       unsigned long a2);
void sbi_set_timer(uint64_t stime_value);
long sbi_send_ipi(unsigned long hart_mask, unsigned long hart_mask_base);
long sbi_hart_start(unsigned long hartid, unsigned long start_addr, unsigned long opaque);
void sbi_system_reset(uint32_t type, uint32_t reason);
#define SBI_RESET_SHUTDOWN    0
#define SBI_RESET_COLD_REBOOT 1
#endif
