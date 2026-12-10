/* TinyKernel - x86 architecture support (32 and 64 bit) */
#include <arch.h>
#include <arch/x86.h>
#include <kernel/thread.h>
#include <tk/debug.h>
#include <platform.h>
#include <stdio.h>
#include <string.h>

struct thread *x86_current_thread;

/* what x86_context_switch pops, lowest address first */
struct context_switch_frame {
#if ARCH_X86_64
    uint64_t r15, r14, r13, r12, rbx, rbp;
    uint64_t rip;
    uint64_t fake_return; /* keeps the stack ABI-aligned, ends backtraces */
#else
    uint32_t edi, esi, ebx, ebp;
    uint32_t eip;
    uint32_t fake_return;
#endif
};

uint32_t x86_cpu_features(void) {
#if ARCH_X86_32
    /* cpuid exists if the ID flag (bit 21) of eflags can be toggled */
    uint32_t f1, f2;
    __asm__ volatile("pushfl; pushfl; xorl $0x200000, (%%esp); popfl; pushfl; popl %0; popfl; pushfl; popl %1"
                     : "=&r"(f1), "=&r"(f2));
    if (((f1 ^ f2) & 0x200000) == 0)
        return 0;
#endif
    uint32_t a, b, c, d;
    x86_cpuid(0, &a, &b, &c, &d);
    if (a < 1)
        return 0;
    x86_cpuid(1, &a, &b, &c, &d);
    return d;
}

void arch_early_init(void) {
    x86_descriptor_init();
    x86_mmu_init();
}

void arch_init(void) {
}

void arch_thread_initialize(thread_t *t) {
    vaddr_t top = ROUNDDOWN((vaddr_t)t->stack + t->stack_size, 16);
    struct context_switch_frame *frame = (struct context_switch_frame *)top - 1;

    memset(frame, 0, sizeof(*frame));
#if ARCH_X86_64
    frame->rip = (uint64_t)&thread_entry_trampoline;
#else
    frame->eip = (uint32_t)&thread_entry_trampoline;
#endif
    t->arch.sp = (vaddr_t)frame;
}

void arch_context_switch(thread_t *oldthread, thread_t *newthread) {
    x86_context_switch(&oldthread->arch.sp, newthread->arch.sp);
}

int arch_backtrace(uintptr_t *pcs, int max) {
    /* frame records: fp[0] = caller's frame pointer, fp[1] = return address */
    uintptr_t *fp = __builtin_frame_address(0);
    thread_t *t = get_current_thread();
    int n = 0;
    while (fp && n < max && IS_ALIGNED(fp, sizeof(uintptr_t))) {
        if (t && t->stack &&
            ((uintptr_t)fp < (uintptr_t)t->stack || (uintptr_t)fp >= (uintptr_t)t->stack + t->stack_size))
            break;
        if ((uintptr_t)fp < 0x1000 || !fp[1])
            break;
        pcs[n++] = fp[1];
        fp = (uintptr_t *)fp[0];
    }
    return n;
}

static const char *const exception_names[32] = {
    "divide error", "debug", "non-maskable interrupt", "breakpoint", "overflow", "bound range exceeded",
    "invalid opcode", "device not available", "double fault", "coprocessor segment overrun",
    "invalid TSS", "segment not present", "stack segment fault", "general protection fault",
    "page fault", "reserved exception", "x87 floating point error", "alignment check",
    "machine check", "SIMD floating point error", "virtualization exception",
    "control protection exception",
};

static void dump_iframe(const struct x86_iframe *f) {
#if ARCH_X86_64
    printf("rax %016llx  rbx %016llx  rcx %016llx\n", (unsigned long long)f->ax, (unsigned long long)f->bx,
           (unsigned long long)f->cx);
    printf("rdx %016llx  rsi %016llx  rdi %016llx\n", (unsigned long long)f->dx, (unsigned long long)f->si,
           (unsigned long long)f->di);
    printf("rbp %016llx  rsp %016llx  r8  %016llx\n", (unsigned long long)f->bp, (unsigned long long)f->sp,
           (unsigned long long)f->r8);
    printf("r9  %016llx  r10 %016llx  r11 %016llx\n", (unsigned long long)f->r9, (unsigned long long)f->r10,
           (unsigned long long)f->r11);
    printf("r12 %016llx  r13 %016llx  r14 %016llx\n", (unsigned long long)f->r12,
           (unsigned long long)f->r13, (unsigned long long)f->r14);
    printf("r15 %016llx  rip %016llx  rflags %08llx\n", (unsigned long long)f->r15,
           (unsigned long long)f->ip, (unsigned long long)f->flags);
    printf("cs %04llx  ss %04llx  cr2 %016lx  cr3 %016lx\n", (unsigned long long)f->cs,
           (unsigned long long)f->ss, x86_get_cr2(), x86_get_cr3());
#else
    printf("eax %08x  ebx %08x  ecx %08x  edx %08x\n", f->ax, f->bx, f->cx, f->dx);
    printf("esi %08x  edi %08x  ebp %08x  esp %08lx\n", f->si, f->di, f->bp,
           (unsigned long)(uintptr_t)(f + 1));
    printf("eip %08x  eflags %08x  cs %04x  cr2 %08lx  cr3 %08lx\n", f->ip, f->flags, f->cs, x86_get_cr2(),
           x86_get_cr3());
#endif
}

static void x86_fault(struct x86_iframe *f) {
    const char *what = (f->vector < 32 && exception_names[f->vector]) ? exception_names[f->vector]
                                                                      : "reserved exception";
    arch_disable_ints();
    tk_panicking = 1; /* make the dump come out even if the console lock is held */
    printf("\n%s (vector %lu), error code %#lx, pc %#lx\n", what, (unsigned long)f->vector,
           (unsigned long)f->err_code, (unsigned long)f->ip);
    if (f->vector == 14) {
        unsigned long err = (unsigned long)f->err_code;
        printf("page fault: %s address %#lx (%s)\n",
               (err & 16) ? "executing" : ((err & 2) ? "writing" : "reading"), x86_get_cr2(),
               (err & 1) ? "protection violation" : "page not mapped");
    }
    dump_iframe(f);
    tk_panicking = 0;
    panic("unhandled %s at pc %#lx\n", what, (unsigned long)f->ip);
}

/* C entry for every vector */
void x86_exception_handler(struct x86_iframe *frame) {
    if (frame->vector >= X86_INT_PLATFORM_BASE) {
        tk_irq_enter();
        platform_irq(frame);
        if (tk_irq_exit())
            thread_preempt();
        return;
    }
    x86_fault(frame);
}
