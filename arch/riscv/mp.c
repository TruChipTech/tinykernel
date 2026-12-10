/* TinyKernel - RISC-V multiprocessor support */
#include <arch.h>
#include <arch/riscv.h>
#include <kernel/mp.h>
#include <kernel/thread.h>
#include <tk/debug.h>
#include <tk/reg.h>

#define CLINT_MSIP(hart) (4 * (hart))

#if WITH_SMP

/* used by start.S */
uint8_t riscv_secondary_stacks[SMP_MAX_CPUS - 1][RISCV_BOOT_STACK_SIZE] __ALIGNED(16);
volatile unsigned int riscv_next_cpu = 1;
volatile unsigned int riscv_secondary_release;

static uintptr_t clint_base;

void riscv_mp_init(uintptr_t clint) {
    clint_base = clint;
}

void arch_mp_send_ipi(uint32_t cpu_mask, enum mp_ipi ipi) {
#if RISCV_S_MODE
    unsigned long hart_mask = 0;
#endif
    for (uint cpu = 0; cpu < SMP_MAX_CPUS; cpu++) {
        if (!(cpu_mask & (1u << cpu)))
            continue;
        __atomic_or_fetch(&riscv_percpu[cpu].ipi_pending, 1u << ipi, __ATOMIC_SEQ_CST);
#if RISCV_S_MODE
        hart_mask |= 1UL << riscv_percpu[cpu].hart;
#else
        REG32(clint_base + CLINT_MSIP(riscv_percpu[cpu].hart)) = 1;
#endif
    }
#if RISCV_S_MODE
    if (hart_mask)
        sbi_send_ipi(hart_mask, 0);
#endif
}

void riscv_software_irq(void) {
    struct riscv_percpu *pc = &riscv_percpu[arch_curr_cpu_num()];

    /* acknowledge first, then collect the reasons: nothing can get lost */
#if RISCV_S_MODE
    riscv_csr_clear(RISCV_CSR_XIP, RISCV_XIE_SOFT);
#else
    REG32(clint_base + CLINT_MSIP(pc->hart)) = 0;
#endif
    unsigned int pending = __atomic_exchange_n(&pc->ipi_pending, 0, __ATOMIC_SEQ_CST);
    if (pending & (1u << MP_IPI_HALT))
        mp_ipi_halt_handler();
    if (pending & (1u << MP_IPI_RESCHEDULE))
        mp_ipi_reschedule_handler();
}

/* C entry of a secondary hart, on its boot stack, interrupts off */
void riscv_secondary_entry(unsigned long cpu, unsigned long hart) {
    riscv_percpu[cpu].hart = (unsigned int)hart;
#if RISCV_S_MODE
    riscv_csr_clear(RISCV_CSR_XIP, RISCV_XIE_SOFT);
#else
    REG32(clint_base + CLINT_MSIP(hart)) = 0; /* the wake-up call from the boot hart */
#endif
    riscv_csr_write(RISCV_CSR_XIE, RISCV_XIE_SOFT | RISCV_XIE_EXT);
    platform_secondary_cpu_init((uint)cpu);
    thread_secondary_cpu_entry();
}

void riscv_start_secondary_cpus(void) {
#if RISCV_S_MODE
    /* the firmware keeps the other harts stopped: ask it to start them */
    for (unsigned long hart = 0; hart < RISCV_MAX_HARTS; hart++) {
        if (hart != riscv_boot_hart)
            sbi_hart_start(hart, (unsigned long)&riscv_secondary_start, 0);
    }
#else
    /* the other harts sleep in start.S: set the flag and poke them */
    __atomic_store_n(&riscv_secondary_release, 1, __ATOMIC_SEQ_CST);
    for (unsigned long hart = 0; hart < RISCV_MAX_HARTS; hart++) {
        if (hart != riscv_boot_hart)
            REG32(clint_base + CLINT_MSIP(hart)) = 1;
    }
#endif
    /* the number of harts is not known up front: give them a moment to check in */
    for (int i = 0; i < 100 && mp_num_online() < SMP_MAX_CPUS; i++)
        thread_sleep_ms(1);
}

#else

void riscv_mp_init(uintptr_t clint) {
}

void riscv_software_irq(void) {
    panic("unexpected software interrupt\n");
}

void riscv_start_secondary_cpus(void) {
}

#endif
