/* TinyKernel - m68k boot code */
#include <tk/asm.h>
#include <arch/m68k.h>

.section .text.boot, "ax"
FUNCTION(_start)
    move.w  #0x2700, %sr                  /* supervisor, interrupts off */
    lea     __boot_stack_top, %sp
    lea     m68k_vectors, %a0
    movec   %a0, %vbr

#ifdef ROMBASE
    /* XIP: copy .data from rom to ram */
    lea     __data_lma, %a0
    lea     __data_start, %a1
    lea     __data_end, %a2
1:  cmpa.l  %a2, %a1
    bcc.s   2f
    move.l  (%a0)+, (%a1)+
    bra.s   1b
2:
#endif
    /* clear .bss */
    lea     __bss_start, %a0
    lea     __bss_end, %a1
1:  cmpa.l  %a1, %a0
    bcc.s   2f
    clr.l   (%a0)+
    bra.s   1b
2:
    suba.l  %a6, %a6                      /* end of the frame pointer chain */
    jsr     tk_main
1:  stop    #0x2700
    bra.s   1b
END_FUNCTION(_start)

/*
 * Every vector leads to the same entry; the handler reads the vector number
 * from the exception frame (68010 and later store it there).
 */
.section .rodata.vectors, "a"
.balign 4
DATA(m68k_vectors)
    .rept 256
    .long   m68k_trap_entry
    .endr
END_DATA(m68k_vectors)

.section .bss.boot_stack, "aw", @nobits
.balign 16
__boot_stack:
    .skip M68K_BOOT_STACK_SIZE
__boot_stack_top:
