/* TinyKernel - ARMv7-A exception vectors */
#include <tk/asm.h>

.arm

/*
 * Faults: build a struct arm_fault_frame on the SVC stack (the kernel always
 * runs in SVC mode, so no per-mode exception stacks are needed) and report.
 */
.macro fault_entry adjust, which
    sub     lr, lr, #\adjust
    srsdb   sp!, #0x13              /* push pc, spsr on the svc stack */
    cps     #0x13
    push    {r0-r12, lr}
    mov     r0, sp
    mov     r1, #\which
    bic     sp, sp, #7
    bl      arm_fault
    b       .
.endm

.section .text.vectors, "ax"
.align 5
FUNCTION(arm_vectors)
    b       _start
    b       arm_undefined
    b       arm_svc
    b       arm_prefetch_abort
    b       arm_data_abort
    b       .
    b       arm_irq_entry
    b       arm_fiq
END_FUNCTION(arm_vectors)

.section .text, "ax"
LOCAL_FUNCTION(arm_undefined)
    fault_entry 4, 0
LOCAL_FUNCTION(arm_svc)
    fault_entry 4, 1
LOCAL_FUNCTION(arm_prefetch_abort)
    fault_entry 4, 2
LOCAL_FUNCTION(arm_data_abort)
    fault_entry 8, 3
LOCAL_FUNCTION(arm_fiq)
    fault_entry 4, 4

LOCAL_FUNCTION(arm_irq_entry)
    sub     lr, lr, #4
    srsdb   sp!, #0x13              /* push return pc, spsr on the svc stack */
    cps     #0x13
    push    {r0-r4, r12, lr}        /* caller saved registers + r4 as scratch */
    mov     r4, sp
    bic     sp, sp, #7              /* the interrupted code may have had sp only 4 byte aligned */
    mov     r0, r4
    bl      arm_irq
    mov     sp, r4
    pop     {r0-r4, r12, lr}
    rfeia   sp!
