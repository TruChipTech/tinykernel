/* TinyKernel - RISC-V architecture support */
#include <arch.h>
#include <arch/riscv.h>
#include <kernel/thread.h>
#include <kernel/mp.h>
#include <tk/debug.h>
#include <platform.h>
#include <string.h>

/* must match riscv_context_switch in asm.S */
struct context_switch_frame {
    unsigned long ra;
    unsigned long s[12];
    unsigned long pad[3];
};

struct riscv_percpu riscv_percpu[SMP_MAX_CPUS];
unsigned long riscv_boot_hart;

void arch_early_init(void) {
    riscv_percpu[0].hart = (unsigned int)riscv_boot_hart;
    /* sources are gated individually: the timer bit is managed by time.c */
    riscv_csr_write(RISCV_CSR_XIE, RISCV_XIE_SOFT | RISCV_XIE_EXT);
}

void arch_init(void) {
    dprintf(INFO, "riscv: RV%d %s mode, boot hart %lu\n", __riscv_xlen,
#if RISCV_S_MODE
            "supervisor",
#else
            "machine",
#endif
            riscv_boot_hart);
}

void arch_thread_initialize(thread_t *t) {
    vaddr_t top = ROUNDDOWN((vaddr_t)t->stack + t->stack_size, 16);
    struct context_switch_frame *frame = (struct context_switch_frame *)top - 1;

    memset(frame, 0, sizeof(*frame));
    frame->ra = (unsigned long)&thread_entry_trampoline;
    t->arch.sp = (vaddr_t)frame;
}

void arch_context_switch(thread_t *oldthread, thread_t *newthread) {
    riscv_context_switch(&oldthread->arch.sp, newthread->arch.sp);
}

int arch_backtrace(uintptr_t *pcs, int max) {
    /* with a frame pointer: fp[-1] = return address, fp[-2] = caller's fp */
    uintptr_t *fp = __builtin_frame_address(0);
    /* a leaf function would not save ra and its frame would look different */
    __asm__ volatile("" : : : "ra");
    thread_t *t = get_current_thread();
    int n = 0;
    while (fp && n < max && IS_ALIGNED(fp, sizeof(uintptr_t))) {
        if (t && t->stack &&
            ((uintptr_t)fp <= (uintptr_t)t->stack || (uintptr_t)fp > (uintptr_t)t->stack + t->stack_size))
            break;
        if (!t || !t->stack) /* boot/idle stack: bounds unknown, do not walk */
            break;
        if (!fp[-1])
            break;
        pcs[n++] = fp[-1];
        fp = (uintptr_t *)fp[-2];
    }
    return n;
}
