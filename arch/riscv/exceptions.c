/* TinyKernel - RISC-V trap dispatch */
#include <arch.h>
#include <arch/riscv.h>
#include <kernel/thread.h>
#include <tk/debug.h>
#include <platform.h>

#define CAUSE_INTERRUPT (1UL << (__riscv_xlen - 1))

static const char *const exception_names[] = {
    "instruction address misaligned", "instruction access fault", "illegal instruction", "breakpoint",
    "load address misaligned", "load access fault", "store address misaligned", "store access fault",
    "ecall from U-mode", "ecall from S-mode", "reserved", "ecall from M-mode",
    "instruction page fault", "load page fault", "reserved", "store page fault",
};

static void dump_iframe(const struct riscv_iframe *f) {
#define R(n) (int)(2 * sizeof(long)), (unsigned long long)f->n
    printf("epc %0*llx  status %0*llx  cause %0*llx  tval %0*llx\n", R(epc), R(status), R(cause), R(tval));
    printf("ra  %0*llx  sp  %0*llx  gp  %0*llx  tp  %0*llx\n", R(ra), R(sp), R(gp), R(tp));
    printf("t0  %0*llx  t1  %0*llx  t2  %0*llx  t3  %0*llx\n", R(t0), R(t1), R(t2), R(t3));
    printf("t4  %0*llx  t5  %0*llx  t6  %0*llx  s0  %0*llx\n", R(t4), R(t5), R(t6), R(s0));
    printf("a0  %0*llx  a1  %0*llx  a2  %0*llx  a3  %0*llx\n", R(a0), R(a1), R(a2), R(a3));
    printf("a4  %0*llx  a5  %0*llx  a6  %0*llx  a7  %0*llx\n", R(a4), R(a5), R(a6), R(a7));
    printf("s1  %0*llx  s2  %0*llx  s3  %0*llx  s4  %0*llx\n", R(s1), R(s2), R(s3), R(s4));
    printf("s5  %0*llx  s6  %0*llx  s7  %0*llx  s8  %0*llx\n", R(s5), R(s6), R(s7), R(s8));
    printf("s9  %0*llx  s10 %0*llx  s11 %0*llx\n", R(s9), R(s10), R(s11));
#undef R
}

static void riscv_exception(struct riscv_iframe *frame) {
    unsigned long cause = frame->cause;
    const char *what = (cause < countof(exception_names)) ? exception_names[cause] : "unknown exception";

    arch_disable_ints();
    tk_panicking = 1; /* get the dump out even if the console lock is held */
    printf("\n%s: cause %lu tval %#lx pc %#lx\n", what, cause, frame->tval, frame->epc);
    dump_iframe(frame);
    tk_panicking = 0;
    panic("unhandled %s at pc %#lx\n", what, frame->epc);
}

void riscv_trap(struct riscv_iframe *frame) {
    unsigned long cause = frame->cause;

    if (!(cause & CAUSE_INTERRUPT)) {
        riscv_exception(frame);
        return;
    }

    tk_irq_enter();
    switch (cause & ~CAUSE_INTERRUPT) {
        case RISCV_IRQ_TIMER:
            riscv_timer_irq();
            break;
        case RISCV_IRQ_SOFT:
            riscv_software_irq();
            break;
        case RISCV_IRQ_EXT:
            platform_irq(frame);
            break;
        default:
            panic("unexpected interrupt, cause %#lx\n", cause);
    }
    if (tk_irq_exit())
        thread_preempt();
}
