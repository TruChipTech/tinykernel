/* TinyKernel - MIPS32 exception entry and context switch */
#include <tk/asm.h>
#include <arch/mips.h>

    .set    noreorder

#define FRAME_SIZE ((MIPS_IFRAME_ARGS + MIPS_IFRAME_SLOTS) * 4)
#define SLOT(n)    (((n) + MIPS_IFRAME_ARGS) * 4)

/* registers at, v0-v1, a0-a3, t0-t7, s0-s7, t8, t9 are slots 0..24, in order */
.macro for_each_low_reg op
    \op     $2, SLOT(1)($sp)
    \op     $3, SLOT(2)($sp)
    \op     $4, SLOT(3)($sp)
    \op     $5, SLOT(4)($sp)
    \op     $6, SLOT(5)($sp)
    \op     $7, SLOT(6)($sp)
    \op     $8, SLOT(7)($sp)
    \op     $9, SLOT(8)($sp)
    \op     $10, SLOT(9)($sp)
    \op     $11, SLOT(10)($sp)
    \op     $12, SLOT(11)($sp)
    \op     $13, SLOT(12)($sp)
    \op     $14, SLOT(13)($sp)
    \op     $15, SLOT(14)($sp)
    \op     $16, SLOT(15)($sp)
    \op     $17, SLOT(16)($sp)
    \op     $18, SLOT(17)($sp)
    \op     $19, SLOT(18)($sp)
    \op     $20, SLOT(19)($sp)
    \op     $21, SLOT(20)($sp)
    \op     $22, SLOT(21)($sp)
    \op     $23, SLOT(22)($sp)
    \op     $24, SLOT(23)($sp)
    \op     $25, SLOT(24)($sp)
    \op     $28, SLOT(25)($sp)
    \op     $30, SLOT(27)($sp)
    \op     $31, SLOT(28)($sp)
.endm

/*
 * Every exception and interrupt lands here (through the vector page) with
 * Status.EXL set.  There is no user mode, so the frame goes onto the
 * interrupted thread's own stack.  k0/k1 are never used by compiled code
 * and are free as scratch.
 */
.section .text.trap, "ax"
    .set    push
    .set    noat
FUNCTION(mips_exception_entry)
    addiu   $sp, $sp, -FRAME_SIZE
    sw      $1, SLOT(MIPS_IFRAME_AT)($sp)
    for_each_low_reg sw
    addiu   $k0, $sp, FRAME_SIZE
    sw      $k0, SLOT(26)($sp)            /* the interrupted sp */
    mfhi    $k0
    mflo    $k1
    sw      $k0, SLOT(MIPS_IFRAME_HI)($sp)
    sw      $k1, SLOT(MIPS_IFRAME_LO)($sp)
    mfc0    $k0, $14, 0
    mfc0    $k1, $12, 0
    sw      $k0, SLOT(MIPS_IFRAME_EPC)($sp)
    sw      $k1, SLOT(MIPS_IFRAME_STATUS)($sp)
    mfc0    $k0, $13, 0
    sw      $k0, SLOT(MIPS_IFRAME_CAUSE)($sp)
    mfc0    $k0, $8, 0
    sw      $k0, SLOT(MIPS_IFRAME_BADVADDR)($sp)

    /*
     * Leave exception level but keep interrupts off: from here on this is
     * ordinary kernel code that may fault again or switch threads.
     */
    ori     $k1, $k1, MIPS_STATUS_IE | MIPS_STATUS_EXL | MIPS_STATUS_ERL | MIPS_STATUS_KSU
    xori    $k1, $k1, MIPS_STATUS_IE | MIPS_STATUS_EXL | MIPS_STATUS_ERL | MIPS_STATUS_KSU
    mtc0    $k1, $12, 0
    ehb

    jal     mips_trap
     addiu  $a0, $sp, SLOT(0)

    /*
     * The handler may have switched threads and come back much later.  The
     * saved Status has EXL set, so loading it keeps interrupts off until
     * eret drops EXL again.
     */
    di
    ehb
    lw      $k0, SLOT(MIPS_IFRAME_HI)($sp)
    lw      $k1, SLOT(MIPS_IFRAME_LO)($sp)
    mthi    $k0
    mtlo    $k1
    lw      $k0, SLOT(MIPS_IFRAME_STATUS)($sp)
    lw      $k1, SLOT(MIPS_IFRAME_EPC)($sp)
    mtc0    $k0, $12, 0
    mtc0    $k1, $14, 0
    ehb
    for_each_low_reg lw
    lw      $1, SLOT(MIPS_IFRAME_AT)($sp)
    addiu   $sp, $sp, FRAME_SIZE
    eret
END_FUNCTION(mips_exception_entry)
    .set    pop

/*
 * void mips_context_switch(vaddr_t *old_sp, vaddr_t new_sp);
 * frame: s0-s7, fp, ra, gp, pad (must match struct context_switch_frame)
 */
.section .text, "ax"
FUNCTION(mips_context_switch)
    addiu   $sp, $sp, -48
    sw      $s0, 0($sp)
    sw      $s1, 4($sp)
    sw      $s2, 8($sp)
    sw      $s3, 12($sp)
    sw      $s4, 16($sp)
    sw      $s5, 20($sp)
    sw      $s6, 24($sp)
    sw      $s7, 28($sp)
    sw      $fp, 32($sp)
    sw      $ra, 36($sp)
    sw      $gp, 40($sp)
    sw      $sp, 0($a0)

    move    $sp, $a1
    lw      $s0, 0($sp)
    lw      $s1, 4($sp)
    lw      $s2, 8($sp)
    lw      $s3, 12($sp)
    lw      $s4, 16($sp)
    lw      $s5, 20($sp)
    lw      $s6, 24($sp)
    lw      $s7, 28($sp)
    lw      $fp, 32($sp)
    lw      $ra, 36($sp)
    lw      $gp, 40($sp)
    jr      $ra
     addiu  $sp, $sp, 48
END_FUNCTION(mips_context_switch)
