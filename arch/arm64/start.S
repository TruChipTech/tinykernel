/* TinyKernel - arm64 boot code */
#include <tk/asm.h>

/* bring the cpu to EL1h no matter where the firmware left us (EL1 or EL2) */
.macro drop_to_el1
    mrs     x9, CurrentEL
    lsr     x9, x9, #2
    cmp     x9, #2
    b.lt    1f
    b.eq    2f
    /* EL3: route everything to a non-secure 64-bit EL2, then fall into the EL2 path */
    mov     x9, #0x5b1              /* SCR_EL3: RW | HCE | SMD | RES1 | NS */
    msr     scr_el3, x9
    mov     x9, #0x3c9              /* SPSR: EL2h, DAIF masked */
    msr     spsr_el3, x9
    adr     x9, 2f
    msr     elr_el3, x9
    eret
2:  /* EL2 -> EL1 */
    mov     x9, #(1 << 31)          /* HCR_EL2.RW: EL1 is 64 bit */
    msr     hcr_el2, x9
    mrs     x9, cnthctl_el2         /* let EL1 use the timers */
    orr     x9, x9, #3
    msr     cnthctl_el2, x9
    msr     cntvoff_el2, xzr
    mov     x9, #0x33ff             /* no trapping of FP etc. to EL2 */
    msr     cptr_el2, x9
    msr     hstr_el2, xzr
    mov     x9, #0x3c5              /* SPSR: EL1h, DAIF masked */
    msr     spsr_el2, x9
    adr     x9, 1f
    msr     elr_el2, x9
    eret
1:
    msr     spsel, #1
    /* SCTLR_EL1: MMU and caches off, RES1 bits set, little endian */
    ldr     x9, =0x30d00800
    msr     sctlr_el1, x9
    /* no trapping of FP/SIMD (the kernel itself is built without them) */
    mov     x9, #(3 << 20)
    msr     cpacr_el1, x9
    adr     x9, arm64_exception_base
    msr     vbar_el1, x9
    isb
.endm

.section .text.boot, "ax"
FUNCTION(_start)
    msr     daifset, #0xf
    drop_to_el1

    /*
     * Some machines (Raspberry Pi) release every core into the image at
     * once.  Only cpu 0 boots the kernel; the others wait to be released.
     */
    mrs     x9, mpidr_el1
    ands    x9, x9, #0xffff
    b.ne    arm64_secondary_park

    adrp    x9, __boot_stack_top
    add     x9, x9, :lo12:__boot_stack_top
    mov     sp, x9

    /* clear .bss */
    adrp    x9, __bss_start
    add     x9, x9, :lo12:__bss_start
    adrp    x10, __bss_end
    add     x10, x10, :lo12:__bss_end
1:  cmp     x9, x10
    b.hs    2f
    str     xzr, [x9], #8
    b       1b
2:
    mov     x29, #0
    mov     x30, #0
    bl      tk_main
    b       .
END_FUNCTION(_start)

/* x9 = cpu number (non zero) */
LOCAL_FUNCTION(arm64_secondary_park)
#if WITH_SMP
    cmp     x9, #SMP_MAX_CPUS
    b.hs    2f
    adrp    x10, arm64_secondary_release
    add     x10, x10, :lo12:arm64_secondary_release
1:  ldr     w11, [x10]
    cbnz    w11, 3f
    wfe
    b       1b
3:  mov     x0, x9
    b       arm64_secondary_start
#endif
2:  wfi
    b       2b

#if WITH_SMP
/* lives in .data: it must survive the boot cpu clearing .bss */
.section .data
.align 2
DATA(arm64_secondary_release)
    .word 0

.section .text.boot, "ax"
/* secondary cpus enter here (PSCI CPU_ON or released from the park loop), x0 = cpu number */
FUNCTION(arm64_secondary_start)
    msr     daifset, #0xf
    mov     x19, x0
    drop_to_el1
    /* sp = arm64_secondary_stacks + cpu * ARCH_DEFAULT_STACK_SIZE (cpu >= 1, so this is the top of slot cpu-1) */
    adrp    x9, arm64_secondary_stacks
    add     x9, x9, :lo12:arm64_secondary_stacks
    mov     x10, #8192
    mul     x10, x10, x19
    add     x9, x9, x10
    mov     sp, x9
    mov     x29, #0
    mov     x30, #0
    mov     x0, x19
    bl      arm64_secondary_entry
    b       .
END_FUNCTION(arm64_secondary_start)
#endif

.section .bss.boot_stack, "aw", %nobits
.align 4
__boot_stack:
    .skip 8192
__boot_stack_top:
