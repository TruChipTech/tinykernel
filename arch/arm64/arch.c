/* TinyKernel - arm64 architecture support */
#include <arch.h>
#include <arch/arm64.h>
#include <kernel/thread.h>
#include <kernel/mp.h>
#include <tk/debug.h>
#include <platform.h>
#include <string.h>

struct context_switch_frame {
    uint64_t fp, lr;
    uint64_t r19_r28[10];
};

void arch_early_init(void) {
}

void arch_init(void) {
}

void arch_thread_initialize(thread_t *t) {
    vaddr_t top = ROUNDDOWN((vaddr_t)t->stack + t->stack_size, 16);
    struct context_switch_frame *frame = (struct context_switch_frame *)top - 1;

    memset(frame, 0, sizeof(*frame));
    frame->lr = (uint64_t)&thread_entry_trampoline;
    t->arch.sp = (vaddr_t)frame;
}

void arch_context_switch(thread_t *oldthread, thread_t *newthread) {
    arm64_context_switch(&oldthread->arch.sp, newthread->arch.sp);
}

int arch_backtrace(uintptr_t *pcs, int max) {
    /* frame records: fp[0] = previous fp, fp[1] = return address */
    uintptr_t *fp = __builtin_frame_address(0);
    thread_t *t = get_current_thread();
    int n = 0;
    while (fp && n < max && IS_ALIGNED(fp, 16)) {
        if (t && t->stack &&
            ((uintptr_t)fp < (uintptr_t)t->stack || (uintptr_t)fp >= (uintptr_t)t->stack + t->stack_size))
            break;
        if (!fp[1])
            break;
        pcs[n++] = fp[1];
        fp = (uintptr_t *)fp[0];
    }
    return n;
}

void arm64_irq(struct arm64_iframe *frame) {
    tk_irq_enter();
    platform_irq(frame);
    if (tk_irq_exit())
        thread_preempt();
}

static void dump_iframe(const struct arm64_iframe *f) {
    for (int i = 0; i < 30; i += 3)
        printf("x%-2d %016llx  x%-2d %016llx  x%-2d %016llx\n", i, (unsigned long long)f->r[i], i + 1,
               (unsigned long long)f->r[i + 1], i + 2, (unsigned long long)f->r[i + 2]);
    printf("x30 %016llx  elr %016llx  spsr %08llx\n", (unsigned long long)f->r[30],
           (unsigned long long)f->elr, (unsigned long long)f->spsr);
}

void arm64_sync_exception(struct arm64_iframe *frame) {
    uint64_t esr = ARM64_READ_SYSREG(esr_el1);
    uint64_t far = ARM64_READ_SYSREG(far_el1);
    unsigned ec = (unsigned)(esr >> 26) & 0x3f;
    const char *what = "synchronous exception";

    switch (ec) {
        case 0x00: what = "undefined instruction"; break;
        case 0x07: what = "FP/SIMD access trap"; break;
        case 0x15: what = "svc"; break;
        case 0x21: what = "instruction abort"; break;
        case 0x22: what = "pc alignment fault"; break;
        case 0x25: what = "data abort"; break;
        case 0x26: what = "sp alignment fault"; break;
        case 0x3c: what = "brk"; break;
    }
    arch_disable_ints();
    tk_panicking = 1; /* make the register dump come out even if the console lock is held */
    printf("\n%s: esr %#llx far %#llx pc %#llx\n", what, (unsigned long long)esr, (unsigned long long)far,
           (unsigned long long)frame->elr);
    dump_iframe(frame);
    tk_panicking = 0;
    panic("unhandled %s at pc %#llx\n", what, (unsigned long long)frame->elr);
}

void arm64_invalid_exception(struct arm64_iframe *frame, unsigned int which) {
    arch_disable_ints();
    tk_panicking = 1;
    dump_iframe(frame);
    tk_panicking = 0;
    panic("invalid exception, vector %u\n", which);
}

#if WITH_SMP
uint8_t arm64_secondary_stacks[SMP_MAX_CPUS - 1][ARCH_DEFAULT_STACK_SIZE] __ALIGNED(16);

/* per-cpu interrupt controller / timer setup, provided by the platform */
void platform_secondary_cpu_init(uint cpu);

void arm64_secondary_entry(uint64_t cpu) {
    platform_secondary_cpu_init((uint)cpu);
    thread_secondary_cpu_entry();
}
#endif
