/* TinyKernel - arm64 exception vectors */
#include <tk/asm.h>

#define IFRAME_SIZE (34 * 8)

.macro push_iframe
    sub     sp, sp, #IFRAME_SIZE
    stp     x0, x1, [sp, #(0 * 8)]
    stp     x2, x3, [sp, #(2 * 8)]
    stp     x4, x5, [sp, #(4 * 8)]
    stp     x6, x7, [sp, #(6 * 8)]
    stp     x8, x9, [sp, #(8 * 8)]
    stp     x10, x11, [sp, #(10 * 8)]
    stp     x12, x13, [sp, #(12 * 8)]
    stp     x14, x15, [sp, #(14 * 8)]
    stp     x16, x17, [sp, #(16 * 8)]
    stp     x18, x19, [sp, #(18 * 8)]
    stp     x20, x21, [sp, #(20 * 8)]
    stp     x22, x23, [sp, #(22 * 8)]
    stp     x24, x25, [sp, #(24 * 8)]
    stp     x26, x27, [sp, #(26 * 8)]
    stp     x28, x29, [sp, #(28 * 8)]
    mrs     x0, elr_el1
    mrs     x1, spsr_el1
    stp     x30, x0, [sp, #(30 * 8)]
    str     x1, [sp, #(32 * 8)]
.endm

.macro pop_iframe
    ldp     x30, x0, [sp, #(30 * 8)]
    ldr     x1, [sp, #(32 * 8)]
    msr     elr_el1, x0
    msr     spsr_el1, x1
    ldp     x0, x1, [sp, #(0 * 8)]
    ldp     x2, x3, [sp, #(2 * 8)]
    ldp     x4, x5, [sp, #(4 * 8)]
    ldp     x6, x7, [sp, #(6 * 8)]
    ldp     x8, x9, [sp, #(8 * 8)]
    ldp     x10, x11, [sp, #(10 * 8)]
    ldp     x12, x13, [sp, #(12 * 8)]
    ldp     x14, x15, [sp, #(14 * 8)]
    ldp     x16, x17, [sp, #(16 * 8)]
    ldp     x18, x19, [sp, #(18 * 8)]
    ldp     x20, x21, [sp, #(20 * 8)]
    ldp     x22, x23, [sp, #(22 * 8)]
    ldp     x24, x25, [sp, #(24 * 8)]
    ldp     x26, x27, [sp, #(26 * 8)]
    ldp     x28, x29, [sp, #(28 * 8)]
    add     sp, sp, #IFRAME_SIZE
.endm

.macro invalid_vector which
    .align 7
    push_iframe
    mov     x0, sp
    mov     x1, #\which
    bl      arm64_invalid_exception
    b       .
.endm

.section .text.vectors, "ax"
.align 11
FUNCTION(arm64_exception_base)
    /* current EL, SP0 (never used) */
    invalid_vector 0
    invalid_vector 1
    invalid_vector 2
    invalid_vector 3

    /* current EL, SPx */
    .align 7
    b       arm64_sync_entry
    .align 7
    b       arm64_irq_entry
    invalid_vector 6
    invalid_vector 7

    /* lower EL, AArch64 (no user mode) */
    invalid_vector 8
    invalid_vector 9
    invalid_vector 10
    invalid_vector 11

    /* lower EL, AArch32 */
    invalid_vector 12
    invalid_vector 13
    invalid_vector 14
    invalid_vector 15
END_FUNCTION(arm64_exception_base)

.section .text, "ax"
LOCAL_FUNCTION(arm64_sync_entry)
    push_iframe
    mov     x0, sp
    bl      arm64_sync_exception
    pop_iframe
    eret

LOCAL_FUNCTION(arm64_irq_entry)
    push_iframe
    mov     x0, sp
    mov     x29, #0
    bl      arm64_irq
    pop_iframe
    eret
