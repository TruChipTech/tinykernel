/* TinyKernel - ARM Cortex-M architecture support */
#include <arch.h>
#include <arch/arm_m.h>
#include <kernel/thread.h>
#include <tk/debug.h>
#include <platform.h>
#include <stdio.h>
#include <string.h>

struct thread *_arm_m_current_thread;

extern char __boot_stack[], __boot_stack_top[];
void _start(void);
void arm_m_irq_entry(void);
void arm_m_pendsv(void);
void arm_m_svc(void);
void arm_m_fault_entry(void);

/*
 * The vector table.  SysTick and every external interrupt share one entry
 * stub; the C dispatcher finds out which one fired from IPSR.
 */
typedef void (*vector_t)(void);
extern const vector_t arm_m_vectab[16 + ARM_M_NUM_IRQS];
const vector_t arm_m_vectab[16 + ARM_M_NUM_IRQS] __USED __SECTION(".text.boot.vectab") = {
    [0] = (vector_t)(uintptr_t)__boot_stack_top,
    [1] = _start,
    [2] = arm_m_fault_entry,  /* NMI */
    [3] = arm_m_fault_entry,  /* HardFault */
    [4] = arm_m_fault_entry,  /* MemManage */
    [5] = arm_m_fault_entry,  /* BusFault */
    [6] = arm_m_fault_entry,  /* UsageFault */
    [7] = arm_m_fault_entry,  /* SecureFault (ARMv8-M) */
    [11] = arm_m_svc,
    [12] = arm_m_fault_entry, /* DebugMonitor */
    [14] = arm_m_pendsv,
    [15 ... 16 + ARM_M_NUM_IRQS - 1] = arm_m_irq_entry,
};

struct context_switch_frame {
    uint32_t r8, r9, r10, r11;
    uint32_t r4, r5, r6, r7;
    uint32_t lr;
};

void arch_early_init(void) {
#if !ARM_M_ARMV6M
    SCB_VTOR = (uint32_t)(uintptr_t)arm_m_vectab;
#endif
    /*
     * PendSV gets the lowest priority so it only runs once every other
     * handler has finished.  SVCall, SysTick and the external interrupts
     * all stay at priority 0: they never preempt each other, which is what
     * the kernel expects of interrupt handlers.
     */
    SCB_SHPR3 = (SCB_SHPR3 & ~(0xffu << 16)) | (0xffu << 16);
#if defined(__ARM_ARCH_8M_MAIN__)
    /* hardware stack limit for the boot/idle stack; threads get theirs at context switch */
    __asm__ volatile("msr msplim, %0" :: "r"(__boot_stack));
#endif
}

void arch_init(void) {
}

void arch_thread_initialize(thread_t *t) {
    vaddr_t top = ROUNDDOWN((vaddr_t)t->stack + t->stack_size, 8);
    struct context_switch_frame *frame = (struct context_switch_frame *)top - 1;

    memset(frame, 0, sizeof(*frame));
    frame->lr = (uint32_t)(uintptr_t)&thread_entry_trampoline; /* has the Thumb bit set */
    t->arch.sp = (vaddr_t)frame;
}

void arch_context_switch(thread_t *oldthread, thread_t *newthread) {
    /* the limit is only used on ARMv8-M (MSPLIM); threads without a known stack run on the boot stack */
    vaddr_t limit = newthread->stack ? (vaddr_t)newthread->stack : (vaddr_t)__boot_stack;
    arm_m_context_switch(&oldthread->arch.sp, newthread->arch.sp, limit);
}

static inline uint32_t read_ipsr(void) {
    uint32_t v;
    __asm__ volatile("mrs %0, ipsr" : "=r"(v));
    return v & 0x1ff;
}

/* SysTick and external interrupts land here (handler mode) */
void arm_m_irq(void) {
    /*
     * Nothing of the same priority can preempt us, but mask anyway so
     * arch_ints_disabled() tells the truth inside handlers.
     */
    arch_disable_ints();
    tk_irq_enter();

    uint32_t vector = read_ipsr();
    if (vector >= 16)
        arm_m_nvic_dispatch(vector - 16);
#if defined(SYSTICK_HZ)
    else if (vector == 15)
        arm_m_systick_irq();
#endif

    if (tk_irq_exit())
        SCB_ICSR = ICSR_PENDSVSET; /* reschedule once we are back in thread mode */
    arch_enable_ints();
}

static const char *const fault_names[] = {
    [2] = "NMI", [3] = "HardFault", [4] = "MemManage fault", [5] = "BusFault",
    [6] = "UsageFault", [7] = "SecureFault", [11] = "unexpected SVCall", [12] = "DebugMonitor",
};

void arm_m_fault(struct arm_m_fault_frame *f, uint32_t exc_return) {
    uint32_t vector = read_ipsr();
    const char *name = (vector < countof(fault_names) && fault_names[vector]) ? fault_names[vector] : "exception";

    tk_panicking = 1; /* the console lock may be held by the faulting context */
    printf("\n%s (vector %u) at pc %#x\n", name, (unsigned)vector, (unsigned)f->hw.pc);
    printf("r0  %08x r1  %08x r2  %08x r3  %08x\n", (unsigned)f->hw.r0, (unsigned)f->hw.r1,
           (unsigned)f->hw.r2, (unsigned)f->hw.r3);
    printf("r4  %08x r5  %08x r6  %08x r7  %08x\n", (unsigned)f->r4, (unsigned)f->r5, (unsigned)f->r6,
           (unsigned)f->r7);
    printf("r8  %08x r9  %08x r10 %08x r11 %08x\n", (unsigned)f->r8, (unsigned)f->r9, (unsigned)f->r10,
           (unsigned)f->r11);
    printf("r12 %08x sp  %08x lr  %08x pc  %08x\n", (unsigned)f->hw.r12, (unsigned)(uintptr_t)(&f->hw + 1),
           (unsigned)f->hw.lr, (unsigned)f->hw.pc);
    printf("psr %08x exc_return %08x\n", (unsigned)f->hw.psr, (unsigned)exc_return);
#if !ARM_M_ARMV6M
    uint32_t cfsr = SCB_CFSR;
    printf("cfsr %08x hfsr %08x", (unsigned)cfsr, (unsigned)SCB_HFSR);
    if (cfsr & (1u << 7))
        printf(" mmfar %08x", (unsigned)SCB_MMFAR);
    if (cfsr & (1u << 15))
        printf(" bfar %08x", (unsigned)SCB_BFAR);
    printf("\n");
    if (cfsr & (1u << 20))
        printf("stack overflow detected by the stack limit register (the frame above is not reliable)\n");
#endif
    tk_panicking = 0;
    panic("unhandled %s at pc %#x\n", name, (unsigned)f->hw.pc);
}
