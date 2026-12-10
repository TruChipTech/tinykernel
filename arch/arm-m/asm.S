/*
 * TinyKernel - ARM Cortex-M startup, context switch and exception glue.
 * Everything here is restricted to the ARMv6-M instruction set so the same
 * code runs on a Cortex-M0 and a Cortex-M55.
 */
#include <tk/asm.h>

    .syntax unified
    .thumb

/* ---------------------------------------------------------------------
 * reset
 */
    .section .text.boot, "ax"
    .thumb_func
FUNCTION(_start)
    cpsid   i
    ldr     r0, =__boot_stack_top
    mov     sp, r0

    /* copy .data out of flash (a no-op for images that run from RAM) */
    ldr     r0, =__data_start
    ldr     r1, =__data_end
    ldr     r2, =__data_lma
    cmp     r0, r2
    beq     2f
1:  cmp     r0, r1
    bhs     2f
    ldr     r3, [r2]
    str     r3, [r0]
    adds    r0, #4
    adds    r2, #4
    b       1b
2:  /* clear .bss */
    ldr     r0, =__bss_start
    ldr     r1, =__bss_end
    movs    r2, #0
3:  cmp     r0, r1
    bhs     4f
    str     r2, [r0]
    adds    r0, #4
    b       3b
4:  bl      tk_main
    b       .
END_FUNCTION(_start)
    .ltorg

    .section .text, "ax"

/* ---------------------------------------------------------------------
 * void arm_m_context_switch(vaddr_t *old_sp, vaddr_t new_sp, vaddr_t new_stack_limit);
 *
 * Plain cooperative switch of the callee saved registers.  It only ever
 * runs in thread mode with interrupts masked.
 */
    .thumb_func
FUNCTION(arm_m_context_switch)
    push    {r4-r7, lr}
    mov     r4, r8
    mov     r5, r9
    mov     r6, r10
    mov     r7, r11
    push    {r4-r7}
    mov     r3, sp
    str     r3, [r0]

#if defined(__ARM_ARCH_8M_MAIN__)
    /* ARMv8-M: let the hardware catch stack overflows of the new thread */
    movs    r3, #0
    msr     msplim, r3
    mov     sp, r1
    msr     msplim, r2
#else
    mov     sp, r1
#endif
    pop     {r4-r7}
    mov     r8, r4
    mov     r9, r5
    mov     r10, r6
    mov     r11, r7
    pop     {r4-r7, pc}
END_FUNCTION(arm_m_context_switch)

/* ---------------------------------------------------------------------
 * common entry for SysTick and all external interrupts
 */
    .thumb_func
FUNCTION(arm_m_irq_entry)
    push    {r4, lr}
    bl      arm_m_irq
    pop     {r4, pc}
END_FUNCTION(arm_m_irq_entry)

/* ---------------------------------------------------------------------
 * Preemption.
 *
 * An interrupt handler that wants the scheduler to run pends PendSV, the
 * lowest priority exception, so it is taken only when no other handler is
 * active and the frame on the stack belongs to the interrupted thread.
 * PendSV pushes a second, fake exception frame that "returns" to
 * arm_m_preempt_trampoline in thread mode with interrupts masked.  The
 * trampoline calls thread_preempt() like any other thread-mode code; when
 * the thread is eventually switched back in it executes svc, whose handler
 * drops its own frame and returns through the original one, restoring the
 * interrupted context exactly (including xPSR and stack alignment).
 */
    .thumb_func
FUNCTION(arm_m_pendsv)
    cpsid   i
    ldr     r0, [sp, #24]               /* interrupted pc */
    ldr     r1, =arm_m_preempt_exit
    ldr     r2, =arm_m_preempt_exit_end
    ldr     r3, =arm_m_preempt_trampoline
    cmp     r0, r1
    blo     1f
    cmp     r0, r2
    bhs     1f
    /*
     * We interrupted the trampoline between re-enabling interrupts and its
     * svc: no new frame needed, just run the trampoline again.
     */
    str     r3, [sp, #24]
    bx      lr
1:  sub     sp, #32
    str     r3, [sp, #24]               /* pc */
    movs    r1, #1
    lsls    r1, r1, #24
    str     r1, [sp, #28]               /* xPSR: just the Thumb bit */
    bx      lr
END_FUNCTION(arm_m_pendsv)

    .balign 4
arm_m_preempt_trampoline:
    bl      thread_preempt
arm_m_preempt_exit:
    cpsie   i
    svc     #0
arm_m_preempt_exit_end:
    b       .

    .thumb_func
FUNCTION(arm_m_svc)
    ldr     r0, [sp, #24]
    ldr     r1, =arm_m_preempt_exit_end
    cmp     r0, r1
    bne     arm_m_fault_entry           /* svc from anywhere else is a bug */
    ldr     r0, [sp, #28]               /* xPSR of the svc frame */
    add     sp, #32
    lsls    r0, r0, #22                 /* bit 9: stack was realigned */
    bpl     1f
    add     sp, #4
1:  bx      lr
END_FUNCTION(arm_m_svc)

/* ---------------------------------------------------------------------
 * faults: hand the stacked frame (plus r4-r11) to C
 */
    .thumb_func
FUNCTION(arm_m_fault_entry)
    cpsid   i
#if defined(__ARM_ARCH_8M_MAIN__)
    /*
     * The fault may be a stack overflow caught by MSPLIM.  Lift the limit
     * and, in that case, report from the boot stack instead of scribbling
     * over whatever lies below the overflowed stack.  The (unreliable)
     * exception frame is copied across for the register dump.
     */
    movs    r0, #0
    msr     msplim, r0
    ldr     r0, =0xE000ED28             /* CFSR */
    ldr     r0, [r0]
    lsls    r0, r0, #11                 /* UFSR.STKOF (bit 20) */
    bpl     2f
    mov     r2, sp
    ldr     r0, =__boot_stack_top
    mov     sp, r0
    sub     sp, #32
    movs    r1, #0
1:  ldr     r3, [r2, r1]
    str     r3, [sp, r1]
    adds    r1, #4
    cmp     r1, #32
    bne     1b
2:
#endif
    push    {r4-r7}
    mov     r4, r8
    mov     r5, r9
    mov     r6, r10
    mov     r7, r11
    push    {r4-r7}
    mov     r0, sp
    mov     r1, lr
    bl      arm_m_fault
    b       .
END_FUNCTION(arm_m_fault_entry)
    .ltorg

    .section .bss.boot_stack, "aw", %nobits
    .balign 8
    .global __boot_stack
__boot_stack:
    .skip ARM_M_BOOT_STACK_SIZE
    .global __boot_stack_top
__boot_stack_top:
