/* TinyKernel - x86 context switch */
#define __ASSEMBLY__ 1
#include <tk/asm.h>

/*
 * void x86_context_switch(vaddr_t *old_sp, vaddr_t new_sp);
 * Only the callee saved registers need saving: this is an ordinary function
 * call for the compiler.  Interrupts are disabled by the caller.
 */
.section .text
#if ARCH_X86_64
.code64
FUNCTION(x86_context_switch)
    pushq   %rbp
    pushq   %rbx
    pushq   %r12
    pushq   %r13
    pushq   %r14
    pushq   %r15
    movq    %rsp, (%rdi)
    movq    %rsi, %rsp
    popq    %r15
    popq    %r14
    popq    %r13
    popq    %r12
    popq    %rbx
    popq    %rbp
    ret
END_FUNCTION(x86_context_switch)
#else
.code32
FUNCTION(x86_context_switch)
    movl    4(%esp), %eax
    movl    8(%esp), %edx
    pushl   %ebp
    pushl   %ebx
    pushl   %esi
    pushl   %edi
    movl    %esp, (%eax)
    movl    %edx, %esp
    popl    %edi
    popl    %esi
    popl    %ebx
    popl    %ebp
    ret
END_FUNCTION(x86_context_switch)
#endif
