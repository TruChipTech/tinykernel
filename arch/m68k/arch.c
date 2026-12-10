/* TinyKernel - m68k architecture support */
#include <arch.h>
#include <arch/m68k.h>
#include <kernel/thread.h>
#include <tk/debug.h>
#include <string.h>

/* must match m68k_context_switch in asm.S */
struct context_switch_frame {
    uint32_t d2_d7[6];
    uint32_t a2_a6[5];
    uint32_t pc;
};

struct thread *m68k_current_thread;

void arch_early_init(void) {
}

void arch_init(void) {
    dprintf(INFO, "m68k: sr %#x\n", m68k_get_sr());
}

void arch_thread_initialize(thread_t *t) {
    vaddr_t top = ROUNDDOWN((vaddr_t)t->stack + t->stack_size, 4);
    struct context_switch_frame *frame = (struct context_switch_frame *)top - 1;

    memset(frame, 0, sizeof(*frame)); /* a6 = 0 ends the frame pointer chain */
    frame->pc = (uint32_t)&thread_entry_trampoline;
    t->arch.sp = (vaddr_t)frame;
}

void arch_context_switch(thread_t *oldthread, thread_t *newthread) {
    m68k_context_switch(&oldthread->arch.sp, newthread->arch.sp);
}

int arch_backtrace(uintptr_t *pcs, int max) {
    /* LINK frames: fp[0] = caller's a6, fp[1] = return address */
    uintptr_t *fp = __builtin_frame_address(0);
    thread_t *t = get_current_thread();
    int n = 0;

    if (!t || !t->stack) /* boot/idle stack: bounds unknown, do not walk */
        return 0;
    while (fp && n < max && IS_ALIGNED(fp, 2)) {
        if ((uintptr_t)fp < (uintptr_t)t->stack ||
            (uintptr_t)fp + 2 * sizeof(uintptr_t) > (uintptr_t)t->stack + t->stack_size)
            break;
        if (!fp[1])
            break;
        pcs[n++] = fp[1];
        fp = (uintptr_t *)fp[0];
    }
    return n;
}
