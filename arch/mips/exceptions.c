/* TinyKernel - MIPS32 exception dispatch */
#include <arch.h>
#include <arch/mips.h>
#include <kernel/thread.h>
#include <tk/debug.h>
#include <platform.h>

static const char *const exception_names[32] = {
    [0] = "interrupt",
    [1] = "TLB modification",
    [2] = "TLB miss (load or fetch)",
    [3] = "TLB miss (store)",
    [4] = "address error (load or fetch)",
    [5] = "address error (store)",
    [6] = "bus error (fetch)",
    [7] = "bus error (data)",
    [8] = "syscall",
    [9] = "breakpoint",
    [10] = "reserved instruction",
    [11] = "coprocessor unusable",
    [12] = "arithmetic overflow",
    [13] = "trap",
    [15] = "floating point exception",
    [23] = "watchpoint",
    [24] = "machine check",
};

static void dump_iframe(const struct mips_iframe *f) {
#define R(n) (unsigned int)f->n
    printf("epc %08x  status %08x  cause %08x  badvaddr %08x\n", R(epc), R(status), R(cause), R(badvaddr));
    printf("at  %08x  v0  %08x  v1  %08x  hi  %08x  lo  %08x\n", R(at), R(v0), R(v1), R(hi), R(lo));
    printf("a0  %08x  a1  %08x  a2  %08x  a3  %08x\n", R(a0), R(a1), R(a2), R(a3));
    printf("t0  %08x  t1  %08x  t2  %08x  t3  %08x\n", R(t0), R(t1), R(t2), R(t3));
    printf("t4  %08x  t5  %08x  t6  %08x  t7  %08x\n", R(t4), R(t5), R(t6), R(t7));
    printf("s0  %08x  s1  %08x  s2  %08x  s3  %08x\n", R(s0), R(s1), R(s2), R(s3));
    printf("s4  %08x  s5  %08x  s6  %08x  s7  %08x\n", R(s4), R(s5), R(s6), R(s7));
    printf("t8  %08x  t9  %08x  gp  %08x  sp  %08x\n", R(t8), R(t9), R(gp), R(sp));
    printf("fp  %08x  ra  %08x\n", R(fp), R(ra));
#undef R
}

static void mips_exception(struct mips_iframe *frame) {
    unsigned int code = MIPS_CAUSE_EXCCODE(frame->cause);
    const char *what = exception_names[code] ? exception_names[code] : "unknown exception";
    /* in a branch delay slot epc points at the branch */
    unsigned int pc = frame->epc + ((frame->cause & MIPS_CAUSE_BD) ? 4 : 0);

    tk_panicking = 1; /* get the dump out even if the console lock is held */
    printf("\n%s: cause %#x badvaddr %#x pc %#x\n", what, (unsigned int)frame->cause,
           (unsigned int)frame->badvaddr, pc);
    dump_iframe(frame);
    tk_panicking = 0;
    panic("unhandled %s at pc %#x\n", what, pc);
}

void mips_trap(struct mips_iframe *frame) {
    if (MIPS_CAUSE_EXCCODE(frame->cause) != 0) {
        mips_exception(frame);
        return;
    }

    /* Cause.IP is live: read it now, not the copy taken at entry */
    uint32_t pending = mips_c0_read(MIPS_C0_CAUSE) & frame->status & MIPS_CAUSE_IP_MASK;

    tk_irq_enter();
    if (pending & MIPS_CAUSE_IP(MIPS_IRQ_TIMER))
        mips_timer_irq();
    if (pending & (MIPS_CAUSE_IP(2) | MIPS_CAUSE_IP(3) | MIPS_CAUSE_IP(4) | MIPS_CAUSE_IP(5) | MIPS_CAUSE_IP(6)))
        platform_irq(pending >> 8);
    if (pending & (MIPS_CAUSE_IP(0) | MIPS_CAUSE_IP(1))) /* software interrupts: unused, just ack */
        mips_c0_write(MIPS_C0_CAUSE, mips_c0_read(MIPS_C0_CAUSE) & ~(MIPS_CAUSE_IP(0) | MIPS_CAUSE_IP(1)));
    if (tk_irq_exit())
        thread_preempt();
}
