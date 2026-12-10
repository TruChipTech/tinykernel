/* TinyKernel - ARMv7-A context switch */
#include <tk/asm.h>

.arm

/* void arm_context_switch(vaddr_t *old_sp, vaddr_t new_sp); */
FUNCTION(arm_context_switch)
    /* callee saved registers; everything else is dead across a call */
    push    {r4-r11, lr}
    str     sp, [r0]
    mov     sp, r1
    pop     {r4-r11, lr}
    bx      lr
END_FUNCTION(arm_context_switch)
