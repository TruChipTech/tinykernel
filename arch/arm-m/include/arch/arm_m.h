/* TinyKernel - ARM Cortex-M definitions */
#pragma once

#include <tk/compiler.h>
#include <tk/types.h>
#include <tk/reg.h>

/* System Control Space */
#define SCS_BASE        0xE000E000u
#define SYST_CSR        REG32(SCS_BASE + 0x010)
#define SYST_RVR        REG32(SCS_BASE + 0x014)
#define SYST_CVR        REG32(SCS_BASE + 0x018)
#define NVIC_ISER(n)    REG32(SCS_BASE + 0x100 + (n) * 4)
#define NVIC_ICER(n)    REG32(SCS_BASE + 0x180 + (n) * 4)
#define NVIC_ICPR(n)    REG32(SCS_BASE + 0x280 + (n) * 4)
#define NVIC_IPR(n)     REG32(SCS_BASE + 0x400 + (n) * 4)
#define SCB_ICSR        REG32(SCS_BASE + 0xD04)
#define SCB_VTOR        REG32(SCS_BASE + 0xD08)
#define SCB_AIRCR       REG32(SCS_BASE + 0xD0C)
#define SCB_CCR         REG32(SCS_BASE + 0xD14)
#define SCB_SHPR2       REG32(SCS_BASE + 0xD1C)
#define SCB_SHPR3       REG32(SCS_BASE + 0xD20)
#define SCB_CFSR        REG32(SCS_BASE + 0xD28)
#define SCB_HFSR        REG32(SCS_BASE + 0xD2C)
#define SCB_MMFAR       REG32(SCS_BASE + 0xD34)
#define SCB_BFAR        REG32(SCS_BASE + 0xD38)

#define ICSR_PENDSVSET  (1u << 28)
#define ICSR_PENDSTSET  (1u << 26)

/* true on cores without VTOR, fault status registers and atomics */
#if defined(__ARM_ARCH_6M__)
#define ARM_M_ARMV6M 1
#else
#define ARM_M_ARMV6M 0
#endif

/* what the cpu pushes on exception entry */
struct arm_m_exception_frame {
    uint32_t r0, r1, r2, r3, r12, lr, pc, psr;
};

/* registers saved by the fault entry stub, followed by the hardware frame */
struct arm_m_fault_frame {
    uint32_t r8, r9, r10, r11, r4, r5, r6, r7;
    struct arm_m_exception_frame hw;
};

/* program SysTick as the kernel tick; clock_hz is the cpu clock feeding it */
void arm_m_systick_init(uint32_t clock_hz);
void arm_m_systick_irq(void);

/* called for every external interrupt with its number (0 based) */
void arm_m_nvic_dispatch(unsigned int irq);

/* platform hook for timer-style exceptions other than SysTick (optional) */
void arm_m_semihosting_exit(int status) __NO_RETURN;
void arm_m_system_reset(void) __NO_RETURN;

/* asm */
void arm_m_context_switch(vaddr_t *old_sp, vaddr_t new_sp, vaddr_t new_stack_limit);
void arm_m_irq(void);
void arm_m_fault(struct arm_m_fault_frame *frame, uint32_t exc_return);
