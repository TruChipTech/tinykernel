/* TinyKernel - multiprocessor glue */
#include <kernel/mp.h>
#include <kernel/thread.h>
#include <tk/debug.h>

volatile mp_cpu_mask_t mp_online_mask;

void mp_set_cpu_online(uint cpu) {
    __atomic_or_fetch(&mp_online_mask, 1u << cpu, __ATOMIC_SEQ_CST);
}

#if WITH_SMP
void mp_reschedule(mp_cpu_mask_t mask) {
    mask &= mp_online_mask & ~(1u << arch_curr_cpu_num());
    if (mask)
        arch_mp_send_ipi(mask, MP_IPI_RESCHEDULE);
}

void mp_ipi_reschedule_handler(void) {
    /*
     * Nothing to compute here: taking the interrupt is the point.  Force a
     * pass through the scheduler at interrupt exit.
     */
    extern void sched_request_resched(void);
    sched_request_resched();
}

void mp_ipi_halt_handler(void) {
    arch_disable_ints();
    for (;;)
        arch_idle();
}

void mp_halt_others(void) {
    mp_cpu_mask_t mask = mp_online_mask & ~(1u << arch_curr_cpu_num());
    if (mask)
        arch_mp_send_ipi(mask, MP_IPI_HALT);
}
#else
void mp_reschedule(mp_cpu_mask_t mask) {}
void mp_halt_others(void) {}
#endif
