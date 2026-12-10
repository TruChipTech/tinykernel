/* TinyKernel - RISC-V trap entry and context switch */
#include <tk/asm.h>
#include <arch/riscv.h>

#if __riscv_xlen == 64
#define STORE sd
#define LOAD  ld
#else
#define STORE sw
#define LOAD  lw
#endif

#define IFRAME_SIZE (RISCV_IFRAME_SLOTS * REGBYTES)

/*
 * Every trap (interrupt or exception) lands here.  The kernel has no user
 * mode, so the trap is always taken on the interrupted thread's own stack.
 */
.section .text.trap, "ax"
.balign 4
FUNCTION(riscv_trap_entry)
    addi    sp, sp, -IFRAME_SIZE
    STORE   ra, 0 * REGBYTES(sp)
    STORE   gp, 2 * REGBYTES(sp)
    STORE   tp, 3 * REGBYTES(sp)
    STORE   t0, 4 * REGBYTES(sp)
    STORE   t1, 5 * REGBYTES(sp)
    STORE   t2, 6 * REGBYTES(sp)
    STORE   s0, 7 * REGBYTES(sp)
    STORE   s1, 8 * REGBYTES(sp)
    STORE   a0, 9 * REGBYTES(sp)
    STORE   a1, 10 * REGBYTES(sp)
    STORE   a2, 11 * REGBYTES(sp)
    STORE   a3, 12 * REGBYTES(sp)
    STORE   a4, 13 * REGBYTES(sp)
    STORE   a5, 14 * REGBYTES(sp)
    STORE   a6, 15 * REGBYTES(sp)
    STORE   a7, 16 * REGBYTES(sp)
    STORE   s2, 17 * REGBYTES(sp)
    STORE   s3, 18 * REGBYTES(sp)
    STORE   s4, 19 * REGBYTES(sp)
    STORE   s5, 20 * REGBYTES(sp)
    STORE   s6, 21 * REGBYTES(sp)
    STORE   s7, 22 * REGBYTES(sp)
    STORE   s8, 23 * REGBYTES(sp)
    STORE   s9, 24 * REGBYTES(sp)
    STORE   s10, 25 * REGBYTES(sp)
    STORE   s11, 26 * REGBYTES(sp)
    STORE   t3, 27 * REGBYTES(sp)
    STORE   t4, 28 * REGBYTES(sp)
    STORE   t5, 29 * REGBYTES(sp)
    STORE   t6, 30 * REGBYTES(sp)
    addi    t0, sp, IFRAME_SIZE
    STORE   t0, 1 * REGBYTES(sp)
    csrr    t0, RISCV_CSR_XEPC
    STORE   t0, RISCV_IFRAME_EPC * REGBYTES(sp)
    csrr    t0, RISCV_CSR_XSTATUS
    STORE   t0, RISCV_IFRAME_STATUS * REGBYTES(sp)
    csrr    t0, RISCV_CSR_XCAUSE
    STORE   t0, RISCV_IFRAME_CAUSE * REGBYTES(sp)
    csrr    t0, RISCV_CSR_XTVAL
    STORE   t0, RISCV_IFRAME_TVAL * REGBYTES(sp)

    mv      a0, sp
    call    riscv_trap

    /*
     * The handler may have switched threads and come back much later,
     * possibly on another hart: status/epc come from our own frame, while
     * tp (current thread) and gp are left alone.
     */
    LOAD    t0, RISCV_IFRAME_STATUS * REGBYTES(sp)
    csrw    RISCV_CSR_XSTATUS, t0
    LOAD    t0, RISCV_IFRAME_EPC * REGBYTES(sp)
    csrw    RISCV_CSR_XEPC, t0
    LOAD    t0, 4 * REGBYTES(sp)
    LOAD    ra, 0 * REGBYTES(sp)
    LOAD    t1, 5 * REGBYTES(sp)
    LOAD    t2, 6 * REGBYTES(sp)
    LOAD    s0, 7 * REGBYTES(sp)
    LOAD    s1, 8 * REGBYTES(sp)
    LOAD    a0, 9 * REGBYTES(sp)
    LOAD    a1, 10 * REGBYTES(sp)
    LOAD    a2, 11 * REGBYTES(sp)
    LOAD    a3, 12 * REGBYTES(sp)
    LOAD    a4, 13 * REGBYTES(sp)
    LOAD    a5, 14 * REGBYTES(sp)
    LOAD    a6, 15 * REGBYTES(sp)
    LOAD    a7, 16 * REGBYTES(sp)
    LOAD    s2, 17 * REGBYTES(sp)
    LOAD    s3, 18 * REGBYTES(sp)
    LOAD    s4, 19 * REGBYTES(sp)
    LOAD    s5, 20 * REGBYTES(sp)
    LOAD    s6, 21 * REGBYTES(sp)
    LOAD    s7, 22 * REGBYTES(sp)
    LOAD    s8, 23 * REGBYTES(sp)
    LOAD    s9, 24 * REGBYTES(sp)
    LOAD    s10, 25 * REGBYTES(sp)
    LOAD    s11, 26 * REGBYTES(sp)
    LOAD    t3, 27 * REGBYTES(sp)
    LOAD    t4, 28 * REGBYTES(sp)
    LOAD    t5, 29 * REGBYTES(sp)
    LOAD    t6, 30 * REGBYTES(sp)
    addi    sp, sp, IFRAME_SIZE
    RISCV_XRET
END_FUNCTION(riscv_trap_entry)

#define CONTEXT_SIZE (16 * REGBYTES)

/* void riscv_context_switch(vaddr_t *old_sp, vaddr_t new_sp); */
.section .text, "ax"
FUNCTION(riscv_context_switch)
    addi    sp, sp, -CONTEXT_SIZE
    STORE   ra, 0 * REGBYTES(sp)
    STORE   s0, 1 * REGBYTES(sp)
    STORE   s1, 2 * REGBYTES(sp)
    STORE   s2, 3 * REGBYTES(sp)
    STORE   s3, 4 * REGBYTES(sp)
    STORE   s4, 5 * REGBYTES(sp)
    STORE   s5, 6 * REGBYTES(sp)
    STORE   s6, 7 * REGBYTES(sp)
    STORE   s7, 8 * REGBYTES(sp)
    STORE   s8, 9 * REGBYTES(sp)
    STORE   s9, 10 * REGBYTES(sp)
    STORE   s10, 11 * REGBYTES(sp)
    STORE   s11, 12 * REGBYTES(sp)
    STORE   sp, 0(a0)

    mv      sp, a1
    LOAD    ra, 0 * REGBYTES(sp)
    LOAD    s0, 1 * REGBYTES(sp)
    LOAD    s1, 2 * REGBYTES(sp)
    LOAD    s2, 3 * REGBYTES(sp)
    LOAD    s3, 4 * REGBYTES(sp)
    LOAD    s4, 5 * REGBYTES(sp)
    LOAD    s5, 6 * REGBYTES(sp)
    LOAD    s6, 7 * REGBYTES(sp)
    LOAD    s7, 8 * REGBYTES(sp)
    LOAD    s8, 9 * REGBYTES(sp)
    LOAD    s9, 10 * REGBYTES(sp)
    LOAD    s10, 11 * REGBYTES(sp)
    LOAD    s11, 12 * REGBYTES(sp)
    addi    sp, sp, CONTEXT_SIZE
    ret
END_FUNCTION(riscv_context_switch)
