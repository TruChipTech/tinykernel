/* TinyKernel - ARM Versatile Express A9 platform */
#include <platform.h>
#include <platform/vexpress-a9.h>
#include <arch.h>
#include <dev/interrupt/arm_gic.h>
#include <dev/timer/arm_a9_gtimer.h>
#include <dev/uart/pl011.h>
#include <kernel/mp.h>
#include <kernel/thread.h>
#include <tk/debug.h>
#include <tk/reg.h>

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
    arm_a9_gtimer_init_percpu();
}

/* the arch start code parks secondary cores until this becomes non zero */
extern volatile uint32_t arm_secondary_release;

static void start_secondary_cpus(void) {
    arm_secondary_release = 1;
    __asm__ volatile("dsb sy\n sev");
    for (uint cpu = 1; cpu < SMP_MAX_CPUS; cpu++) {
        for (int i = 0; i < 200 && !mp_is_cpu_online(cpu); i++)
            thread_sleep_ms(1);
    }
}
#endif

void platform_early_init(void) {
    pl011_init_early(UART0_BASE);
    arm_gic_init(GICD_BASE, GICC_BASE);
    arm_a9_gtimer_init(GTIMER_BASE, ARM_A9_GTIMER_INT, VEXPRESS_GTIMER_HZ);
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
    if (action == HALT_ACTION_SHUTDOWN)
        REG32(SYS_CFGCTRL) = SYS_CFG_START | SYS_CFG_WRITE | SYS_CFG_SHUTDOWN;
    else if (action == HALT_ACTION_REBOOT)
        REG32(SYS_CFGCTRL) = SYS_CFG_START | SYS_CFG_WRITE | SYS_CFG_REBOOT;
    dprintf(ALWAYS, "system halted\n");
    for (;;)
        arch_idle();
}
