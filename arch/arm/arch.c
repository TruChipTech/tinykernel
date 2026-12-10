/* TinyKernel - ARMv7-A architecture support */
#include <arch.h>
#include <arch/arm.h>
#include <kernel/thread.h>
#include <kernel/mp.h>
#include <tk/debug.h>
#include <platform.h>
#include <string.h>

struct context_switch_frame {
    uint32_t r4_r11[8];
    uint32_t lr;
};

void arch_early_init(void) {
}

void arch_init(void) {
}

void arch_thread_initialize(thread_t *t) {
    vaddr_t top = ROUNDDOWN((vaddr_t)t->stack + t->stack_size, 8);
    struct context_switch_frame *frame = (struct context_switch_frame *)top - 1;

    memset(frame, 0, sizeof(*frame));
    frame->lr = (uint32_t)&thread_entry_trampoline;
    t->arch.sp = (vaddr_t)frame;
}

void arch_context_switch(thread_t *oldthread, thread_t *newthread) {
    arm_context_switch(&oldthread->arch.sp, newthread->arch.sp);
}

int arch_backtrace(uintptr_t *pcs, int max) {
    /* gcc ARM-state frames: fp[0] = return address, fp[-1] = previous fp */
    uintptr_t *fp = __builtin_frame_address(0);
    thread_t *t = get_current_thread();
    int n = 0;

    /* without stack bounds (boot/idle context) the walk can not be validated */
    if (!t || !t->stack)
        return 0;
    while (fp && n < max && IS_ALIGNED(fp, 4)) {
        if ((uintptr_t)fp < (uintptr_t)t->stack + sizeof(uintptr_t) ||
            (uintptr_t)fp >= (uintptr_t)t->stack + t->stack_size)
            break;
        if (!fp[0])
            break;
        pcs[n++] = fp[0];
        fp = (uintptr_t *)fp[-1];
    }
    return n;
}

void arm_irq(struct arm_iframe *frame) {
    tk_irq_enter();
    platform_irq(frame);
    if (tk_irq_exit())
        thread_preempt();
}

#define U(x) ((unsigned int)(x))

void arm_fault(struct arm_fault_frame *f, unsigned int which) {
    static const char *const names[] = { "undefined instruction", "svc", "prefetch abort", "data abort",
                                         "fiq" };
    const char *what = which < countof(names) ? names[which] : "exception";
    uint32_t dfsr = ARM_READ_CP15(0, c5, c0, 0);
    uint32_t dfar = ARM_READ_CP15(0, c6, c0, 0);
    uint32_t ifsr = ARM_READ_CP15(0, c5, c0, 1);
    uint32_t ifar = ARM_READ_CP15(0, c6, c0, 2);

    arch_disable_ints();
    tk_panicking = 1; /* make the register dump come out even if the console lock is held */
    printf("\n%s: pc %#x", what, U(f->pc));
    if (which == ARM_FAULT_DATA)
        printf(" dfsr %#x dfar %#x", U(dfsr), U(dfar));
    else if (which == ARM_FAULT_PREFETCH)
        printf(" ifsr %#x ifar %#x", U(ifsr), U(ifar));
    printf("\n");
    for (int i = 0; i < 12; i += 4)
        printf("r%-2d %08x  r%-2d %08x  r%-2d %08x  r%-2d %08x\n", i, U(f->r[i]), i + 1, U(f->r[i + 1]),
               i + 2, U(f->r[i + 2]), i + 3, U(f->r[i + 3]));
    printf("r12 %08x  sp  %08x  lr  %08x  pc  %08x\nspsr %08x\n", U(f->r[12]), U((uintptr_t)(f + 1)),
           U(f->lr), U(f->pc), U(f->spsr));
    tk_panicking = 0;
    panic("unhandled %s at pc %#x\n", what, U(f->pc));
}

#if WITH_SMP
uint8_t arm_secondary_stacks[SMP_MAX_CPUS - 1][ARCH_DEFAULT_STACK_SIZE] __ALIGNED(8);

/* per-cpu interrupt controller / timer setup, provided by the platform */
void platform_secondary_cpu_init(uint cpu);

void arm_secondary_entry(uint32_t cpu) {
    platform_secondary_cpu_init((uint)cpu);
    thread_secondary_cpu_entry();
}
#endif
