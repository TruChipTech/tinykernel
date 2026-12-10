/* TinyKernel - MIPS32 architecture support */
#include <arch.h>
#include <arch/mips.h>
#include <kernel/thread.h>
#include <tk/debug.h>
#include <string.h>

/* must match mips_context_switch in asm.S */
struct context_switch_frame {
    uint32_t s[8];
    uint32_t fp;
    uint32_t ra;
    uint32_t gp;
    uint32_t pad;
};

struct thread *mips_current_thread;

void arch_early_init(void) {
    /* start.S installed the vector page; open the timer line, the platform
     * unmasks the lines of its interrupt controller(s) itself */
    mips_c0_write(MIPS_C0_STATUS, mips_c0_read(MIPS_C0_STATUS) | MIPS_STATUS_IM(MIPS_IRQ_TIMER));
}

void arch_init(void) {
    dprintf(INFO, "mips: MIPS32 %s endian, prid %#x, count %u Hz\n",
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
            "big",
#else
            "little",
#endif
            (unsigned int)mips_c0_read(MIPS_C0_PRID), (unsigned int)mips_timer_rate());
}

void arch_thread_initialize(thread_t *t) {
    /* o32: a callee may store its register arguments in the 16 bytes above its entry sp */
    vaddr_t top = ROUNDDOWN((vaddr_t)t->stack + t->stack_size, 8) - 16;
    struct context_switch_frame *frame = (struct context_switch_frame *)top - 1;

    memset(frame, 0, sizeof(*frame));
    frame->ra = (uint32_t)&thread_entry_trampoline;
    t->arch.sp = (vaddr_t)frame;
}

void arch_context_switch(thread_t *oldthread, thread_t *newthread) {
    mips_context_switch(&oldthread->arch.sp, newthread->arch.sp);
}
