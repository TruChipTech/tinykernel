/* TinyKernel - x86 exception/interrupt entry stubs (32 and 64 bit) */
#define __ASSEMBLY__ 1
#include <tk/asm.h>

/*
 * One tiny stub per vector: push a dummy error code where the cpu does not
 * push one, push the vector number, and join the common path which builds a
 * struct x86_iframe on the interrupted context's stack.
 */
.altmacro

.macro isr_stub n
    .p2align 2
isr_\n:
    .set has_err, 0
    .if \n == 8
    .set has_err, 1
    .endif
    .if \n >= 10
    .if \n <= 14
    .set has_err, 1
    .endif
    .endif
    .if \n == 17
    .set has_err, 1
    .endif
    .if \n == 21
    .set has_err, 1
    .endif
    .if \n == 29
    .set has_err, 1
    .endif
    .if \n == 30
    .set has_err, 1
    .endif
    .if has_err == 0
    push    $0
    .endif
    push    $\n
    jmp     isr_common
.endm

.macro isr_ref n
#if ARCH_X86_64
    .quad isr_\n
#else
    .long isr_\n
#endif
.endm

.section .text
#if ARCH_X86_64
.code64
#else
.code32
#endif

.set i, 0
.rept 256
    isr_stub %i
    .set i, i + 1
.endr

#if ARCH_X86_64
isr_common:
    pushq   %r15
    pushq   %r14
    pushq   %r13
    pushq   %r12
    pushq   %r11
    pushq   %r10
    pushq   %r9
    pushq   %r8
    pushq   %rax
    pushq   %rcx
    pushq   %rdx
    pushq   %rbx
    pushq   %rbp
    pushq   %rsi
    pushq   %rdi
    cld
    movq    %rsp, %rdi
    call    x86_exception_handler
    popq    %rdi
    popq    %rsi
    popq    %rbp
    popq    %rbx
    popq    %rdx
    popq    %rcx
    popq    %rax
    popq    %r8
    popq    %r9
    popq    %r10
    popq    %r11
    popq    %r12
    popq    %r13
    popq    %r14
    popq    %r15
    addq    $16, %rsp               /* vector + error code */
    iretq
#else
isr_common:
    pushal
    cld
    pushl   %esp
    call    x86_exception_handler
    addl    $4, %esp
    popal
    addl    $8, %esp                /* vector + error code */
    iretl
#endif

.section .rodata
.p2align 3
DATA(x86_isr_table)
.set i, 0
.rept 256
    isr_ref %i
    .set i, i + 1
.endr
