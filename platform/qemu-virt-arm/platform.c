/* TinyKernel - QEMU virt (arm/arm64) platform */
#include <platform.h>
#include <platform/qemu-virt.h>
#include <arch.h>
#include <dev/interrupt/arm_gic.h>
#include <dev/power/psci.h>
#include <dev/timer/arm_generic.h>
#include <dev/uart/pl011.h>
#include <kernel/mp.h>
#include <kernel/thread.h>
#include <tk/debug.h>

#if WITH_SMP
static void ipi_reschedule(void *arg) {
    mp_ipi_reschedule_handler();
}

static void ipi_halt(void *arg) {
    mp_ipi_halt_handler();
}

void arch_mp_send_ipi(uint32_t cpu_mask, enum mp_ipi ipi) {
    arm_gic_send_sgi(ipi == MP_IPI_HALT ? SGI_HALT : SGI_RESCHEDULE, cpu_mask);
}

void platform_secondary_cpu_init(uint cpu);
void platform_secondary_cpu_init(uint cpu) {
    arm_gic_init_percpu();
    arm_generic_timer_init_percpu();
}

extern void arm_secondary_start(void);
extern void arm64_secondary_start(void);

static void start_secondary_cpus(void) {
    for (uint cpu = 1; cpu < SMP_MAX_CPUS; cpu++) {
#if ARCH_ARM64
        long ret = psci_cpu_on(cpu, (uintptr_t)&arm64_secondary_start, cpu);
#else
        long ret = psci_cpu_on(cpu, (uintptr_t)&arm_secondary_start, cpu);
#endif
        if (ret != 0) {
            /* fewer cpus than SMP_MAX_CPUS were given to qemu: that is fine */
            dprintf(SPEW, "cpu %u not started (psci %ld)\n", cpu, ret);
            break;
        }
        /* wait for it so the boot log stays readable */
        for (int i = 0; i < 1000 && !mp_is_cpu_online(cpu); i++)
            thread_sleep_ms(1);
    }
}
#endif

void platform_early_init(void) {
    pl011_init_early(UART0_BASE);
    arm_gic_init(GICD_BASE, GICC_BASE);
    arm_generic_timer_init(ARM_GENERIC_TIMER_VIRT_INT, 0);
}

void platform_init(void) {
    pl011_init(UART0_INT);
#if WITH_SMP
    register_int_handler(SGI_RESCHEDULE, ipi_reschedule, NULL);
    register_int_handler(SGI_HALT, ipi_halt, NULL);
    start_secondary_cpus();
#endif
}

void platform_dputc(char c) {
    pl011_putc(c);
}

int platform_dgetc(char *c) {
    return pl011_getc(c);
}

void platform_halt(platform_halt_action action, platform_halt_reason reason) {
    arch_disable_ints();
    mp_halt_others();
    switch (action) {
        case HALT_ACTION_SHUTDOWN:
            psci_system_off();
            break;
        case HALT_ACTION_REBOOT:
            psci_system_reset();
            break;
        default:
            break;
    }
    dprintf(ALWAYS, "system halted\n");
    for (;;)
        arch_idle();
}
