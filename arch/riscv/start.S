/* TinyKernel - RISC-V boot code */
#include <tk/asm.h>
#include <arch/riscv.h>

#if __riscv_xlen == 64
#define STORE sd
#define LOAD  ld
#else
#define STORE sw
#define LOAD  lw
#endif

/* common per-hart setup: interrupts off, gp, trap vector */
.macro hart_setup
    csrw    RISCV_CSR_XIE, zero
    csrci   RISCV_CSR_XSTATUS, RISCV_XSTATUS_IE
.option push
.option norelax
    la      gp, __global_pointer$
.option pop
    la      t0, riscv_trap_entry
    csrw    RISCV_CSR_XTVEC, t0
    li      tp, 0
.endm

.section .text.boot, "ax"
FUNCTION(_start)
    hart_setup
#if RISCV_S_MODE
    /* SBI hands us the hart id in a0 and starts exactly one hart here */
    mv      s1, a0
#else
    csrr    s1, mhartid
#ifndef ROMBASE
    /*
     * Machine mode: every hart starts here at once.  The first one to grab
     * the lock boots the system, the others wait to be released.
     * (XIP images are for single hart MCUs and .data is not usable yet.)
     */
    la      t0, riscv_boot_lottery
    li      t1, 1
    amoswap.w t1, t1, (t0)
    bnez    t1, secondary_park
#endif
#endif
    la      sp, __boot_stack_top

#ifdef ROMBASE
    /* XIP: copy .data from flash to ram */
    la      t0, __data_lma
    la      t1, __data_start
    la      t2, __data_end
1:  bgeu    t1, t2, 2f
    lw      t3, 0(t0)
    sw      t3, 0(t1)
    addi    t0, t0, 4
    addi    t1, t1, 4
    j       1b
2:
#endif
    /* clear .bss */
    la      t0, __bss_start
    la      t1, __bss_end
1:  bgeu    t0, t1, 2f
    STORE   zero, 0(t0)
    addi    t0, t0, REGBYTES
    j       1b
2:
    csrw    RISCV_CSR_XSCRATCH, zero      /* this is cpu 0 */
    la      t0, riscv_boot_hart
    STORE   s1, 0(t0)
    li      s0, 0
    li      ra, 0
    call    tk_main
1:  wfi
    j       1b
END_FUNCTION(_start)

#if RISCV_M_MODE && !defined(ROMBASE)
LOCAL_FUNCTION(secondary_park)
#if WITH_SMP
    /* sleep until the boot hart raises our software interrupt and the release flag */
    li      t0, RISCV_XIE_SOFT
    csrw    RISCV_CSR_XIE, t0
1:  wfi
    la      t0, riscv_secondary_release
    lw      t0, 0(t0)
    beqz    t0, 1b
    csrw    RISCV_CSR_XIE, zero
    mv      a0, s1
    j       riscv_secondary_start
#else
1:  wfi
    j       1b
#endif
#endif

#if WITH_SMP
/*
 * Secondary hart entry, a0 = hart id.  Reached from secondary_park (machine
 * mode) or directly from the firmware via SBI HSM hart_start (supervisor).
 * Cpu numbers are handed out first come, first served.
 */
FUNCTION(riscv_secondary_start)
    mv      s1, a0
    hart_setup
    la      t0, riscv_next_cpu
    li      t1, 1
    amoadd.w s2, t1, (t0)
    li      t1, SMP_MAX_CPUS
    bgeu    s2, t1, 9f
    csrw    RISCV_CSR_XSCRATCH, s2
    /* sp = riscv_secondary_stacks + cpu * size: the top of slot cpu-1 */
    la      sp, riscv_secondary_stacks
    li      t0, RISCV_BOOT_STACK_SIZE
    mul     t0, t0, s2
    add     sp, sp, t0
    li      s0, 0
    li      ra, 0
    mv      a0, s2
    mv      a1, s1
    call    riscv_secondary_entry
9:  wfi                                   /* more harts than SMP_MAX_CPUS: stay parked */
    j       9b
END_FUNCTION(riscv_secondary_start)
#endif

#if RISCV_M_MODE && !defined(ROMBASE)
.section .data
.balign 4
riscv_boot_lottery:
    .word 0
#endif

.section .bss.boot_stack, "aw", %nobits
.balign 16
__boot_stack:
    .skip RISCV_BOOT_STACK_SIZE
__boot_stack_top:
