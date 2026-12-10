/* TinyKernel - Cortex-M reset / halt / QEMU exit */
#include <arch/arm_m.h>
#include <arch.h>
#include <platform.h>
#include <tk/debug.h>

void arm_m_system_reset(void) {
    SCB_AIRCR = 0x05FA0004; /* VECTKEY | SYSRESETREQ */
    for (;;)
        ;
}

/* ARM semihosting SYS_EXIT_EXTENDED: ends the debug session / exits QEMU */
void arm_m_semihosting_exit(int status) {
    static uint32_t block[2];
    block[0] = 0x20026; /* ADP_Stopped_ApplicationExit */
    block[1] = (uint32_t)status;
    register uint32_t r0 __asm__("r0") = 0x20;
    register uint32_t *r1 __asm__("r1") = block;
    __asm__ volatile("bkpt 0xab" : "+r"(r0) : "r"(r1) : "memory");
    for (;;)
        ;
}

/* default for all Cortex-M platforms */
__WEAK void platform_halt(platform_halt_action action, platform_halt_reason reason) {
    arch_disable_ints();
    switch (action) {
        case HALT_ACTION_REBOOT:
            arm_m_system_reset();
        case HALT_ACTION_SHUTDOWN:
#if ARM_M_SEMIHOSTING
            arm_m_semihosting_exit(reason == HALT_REASON_TEST_FAIL ? 1 : 0);
#endif
            break;
        default:
            break;
    }
    dprintf(ALWAYS, "system halted\n");
    for (;;)
        ;
}
