/* TinyKernel - MIPS32 boot code and exception vectors */
#include <tk/asm.h>
#include <arch/mips.h>

    .set    noreorder

.section .text.boot, "ax"
FUNCTION(_start)
    /* kernel mode, interrupts off, all sources masked; keep the boot vectors for now */
    li      $t0, MIPS_STATUS_BEV
    mtc0    $t0, $12, 0
    ehb
    mtc0    $zero, $13, 0                 /* Cause: IV = 0, no software interrupts */
    ehb
    /* our own vector page (EBase can only be written while BEV is set) */
    la      $t0, mips_vectors
    mtc0    $t0, $15, 1
    ehb
    mtc0    $zero, $12, 0                 /* BEV off */
    ehb

    la      $sp, __boot_stack_top
    addiu   $sp, $sp, -16                 /* o32 argument save area */
    move    $gp, $zero

    /* clear .bss */
    la      $t0, __bss_start
    la      $t1, __bss_end
1:  sltu    $t2, $t0, $t1
    beqz    $t2, 2f
     nop
    sw      $zero, 0($t0)
    b       1b
     addiu  $t0, $t0, 4
2:
    move    $fp, $zero
    jal     tk_main
     move   $ra, $zero
3:  wait
    b       3b
     nop
END_FUNCTION(_start)

/*
 * The vector page, EBase points here.  Offsets are fixed by the
 * architecture: 0x000 TLB refill, 0x100 cache error, 0x180 everything else,
 * 0x200 interrupts when Cause.IV is set.  All go to the common entry.
 */
.macro vector
    la      $k0, mips_exception_entry
    jr      $k0
     nop
.endm

.section .text.vectors, "ax"
    .balign 4096
    .global mips_vectors
mips_vectors:
    vector
    .org    0x100
    vector
    .org    0x180
    vector
    .org    0x200
    vector

.section .bss.boot_stack, "aw", %nobits
    .balign 16
__boot_stack:
    .skip   MIPS_BOOT_STACK_SIZE
__boot_stack_top:
