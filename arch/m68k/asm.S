/* TinyKernel - m68k trap entry and context switch */
#include <tk/asm.h>
#include <arch/m68k.h>

/*
 * Common entry for interrupts and exceptions.  The kernel runs entirely in
 * supervisor mode on the interrupt stack pointer (SR.M = 0), so the trap is
 * always taken on the interrupted thread's own stack.
 *
 * The cpu raises the priority mask only to the level of the interrupt it
 * accepted; go to level 7 straight away so handlers never nest.  (A higher
 * level interrupt slipping in before this instruction is harmless: it runs
 * to completion and returns here.)
 */
.section .text.trap, "ax"
.balign 4
FUNCTION(m68k_trap_entry)
    ori.w   #0x0700, %sr
    movem.l %d0-%d7/%a0-%a6, -(%sp)
    move.l  %sp, -(%sp)                   /* struct m68k_iframe * */
    suba.l  %a6, %a6                      /* backtraces stop here */
    jsr     m68k_trap
    addq.l  #4, %sp
    movem.l (%sp)+, %d0-%d7/%a0-%a6
    rte
END_FUNCTION(m68k_trap_entry)

/*
 * void m68k_context_switch(vaddr_t *old_sp, vaddr_t new_sp);
 * Called like any C function, so only the callee-saved registers
 * (d2-d7, a2-a6) need to survive.
 */
.section .text, "ax"
.balign 4
FUNCTION(m68k_context_switch)
    move.l  4(%sp), %a0
    move.l  8(%sp), %a1
    movem.l %d2-%d7/%a2-%a6, -(%sp)
    move.l  %sp, (%a0)
    move.l  %a1, %sp
    movem.l (%sp)+, %d2-%d7/%a2-%a6
    rts
END_FUNCTION(m68k_context_switch)
