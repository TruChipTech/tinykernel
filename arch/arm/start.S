/* TinyKernel - ARMv7-A boot code */
#include <tk/asm.h>

.arch_extension virt
.arm

/*
 * Common cpu setup: get to SVC mode with interrupts masked (leaving HYP mode
 * if the firmware started us there), MMU/caches/alignment traps off, and our
 * vector table installed.  Clobbers r4, r5.
 */
.macro cpu_setup
    cpsid   aif
    mrs     r4, cpsr
    and     r5, r4, #0x1f
    cmp     r5, #0x1a               /* HYP mode? */
    bne     1f
    bic     r4, r4, #0x1f
    orr     r4, r4, #0x13           /* SVC */
    orr     r4, r4, #0x1c0          /* A, I, F masked */
    msr     spsr_cxsf, r4
    adr     r5, 2f
    msr     elr_hyp, r5
    eret
1:  cps     #0x13
2:  mrc     p15, 0, r4, c1, c0, 0   /* SCTLR */
    bic     r4, r4, #(1 << 0)       /* M: mmu off */
    bic     r4, r4, #(1 << 1)       /* A: no alignment faults */
    bic     r4, r4, #(1 << 2)       /* C: data cache off */
    bic     r4, r4, #(1 << 13)      /* V: low vectors (use VBAR) */
    bic     r4, r4, #(1 << 30)      /* TE: exceptions in ARM state */
    mcr     p15, 0, r4, c1, c0, 0
    ldr     r4, =arm_vectors
    mcr     p15, 0, r4, c12, c0, 0  /* VBAR */
    isb
.endm

.section .text.boot, "ax"
FUNCTION(_start)
    cpu_setup

    /*
     * Some machines (Raspberry Pi) release every core into the image at
     * once.  Only cpu 0 boots the kernel; the others wait to be released.
     */
    mrc     p15, 0, r4, c0, c0, 5   /* MPIDR */
    ands    r4, r4, #0xff
    bne     arm_secondary_park

    ldr     sp, =__boot_stack_top

    /* clear .bss */
    ldr     r4, =__bss_start
    ldr     r5, =__bss_end
    mov     r6, #0
1:  cmp     r4, r5
    strlo   r6, [r4], #4
    blo     1b

    mov     fp, #0
    mov     lr, #0
    bl      tk_main
    b       .
END_FUNCTION(_start)

/* r4 = cpu number (non zero) */
LOCAL_FUNCTION(arm_secondary_park)
#if WITH_SMP
    cmp     r4, #SMP_MAX_CPUS
    bhs     2f
    ldr     r5, =arm_secondary_release
1:  ldr     r6, [r5]
    cmp     r6, #0
    moveq   r6, #0
    wfeeq
    beq     1b
    mov     r0, r4
    b       arm_secondary_start
#endif
2:  wfi
    b       2b

#if WITH_SMP
/* secondary cpus enter here (PSCI CPU_ON or released from the park loop), r0 = cpu number */
FUNCTION(arm_secondary_start)
    mov     r7, r0
    cpu_setup
    /* sp = arm_secondary_stacks + cpu * 4096 (cpu >= 1: the top of slot cpu-1) */
    ldr     r4, =arm_secondary_stacks
    add     sp, r4, r7, lsl #12
    mov     fp, #0
    mov     lr, #0
    mov     r0, r7
    bl      arm_secondary_entry
    b       .
END_FUNCTION(arm_secondary_start)

/* lives in .data: it must survive the boot cpu clearing .bss */
.section .data
.align 2
DATA(arm_secondary_release)
    .word 0
#endif

.section .bss.boot_stack, "aw", %nobits
.align 3
__boot_stack:
    .skip 4096
__boot_stack_top:
