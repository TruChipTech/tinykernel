/*
 * TinyKernel - architecture interface.
 *
 * Every arch additionally provides <arch/arch_ops.h> (inline primitives) and
 * <arch/arch_thread.h> (struct arch_thread).  See docs/porting.md.
 */
#pragma once

#include <tk/compiler.h>
#include <tk/types.h>

struct thread;

/* called on the boot cpu before the heap/console exist */
void arch_early_init(void);
/* called from the init thread */
void arch_init(void);

/* prepare t->arch so the first switch to t enters thread_entry_trampoline() */
void arch_thread_initialize(struct thread *t);
/* cooperative switch; called with the scheduler lock held, interrupts off */
void arch_context_switch(struct thread *oldthread, struct thread *newthread);

/* walk the current call stack, store up to 'max' return addresses */
int arch_backtrace(uintptr_t *pcs, int max);

#if WITH_SMP
enum mp_ipi { MP_IPI_RESCHEDULE = 0, MP_IPI_HALT = 1 };
void arch_mp_send_ipi(uint32_t cpu_mask, enum mp_ipi ipi);
#endif

/*
 * <arch/arch_ops.h> must provide (as static inlines or macros):
 *
 *   void arch_enable_ints(void);
 *   void arch_disable_ints(void);
 *   bool arch_ints_disabled(void);
 *   void arch_idle(void);                 wait for interrupt
 *   void arch_spinloop_pause(void);
 *   uint arch_curr_cpu_num(void);
 *   struct thread *arch_get_current_thread(void);
 *   void arch_set_current_thread(struct thread *);
 *   ARCH_DEFAULT_STACK_SIZE
 */
#include <arch/arch_ops.h>
