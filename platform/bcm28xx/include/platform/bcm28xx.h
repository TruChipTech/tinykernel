/* TinyKernel - BCM2836/BCM2837 (Raspberry Pi 2/3) definitions */
#pragma once

#define BCM_PERIPH_BASE     0x3f000000
#define ARMCTRL_INTC_BASE   (BCM_PERIPH_BASE + 0x00b200)   /* legacy "GPU" interrupt controller */
#define PM_BASE             (BCM_PERIPH_BASE + 0x100000)   /* power management / watchdog */
#define UART0_BASE          (BCM_PERIPH_BASE + 0x201000)   /* PL011 */
#define MINIUART_BASE       (BCM_PERIPH_BASE + 0x215040)
#define ARM_LOCAL_BASE      0x40000000                     /* BCM2836 per-core controller */

/*
 * Interrupt vector numbers:
 *    0 - 63   GPU/peripheral interrupts (pending registers 1 and 2)
 *   64 - 71   ARM "basic" interrupts
 *   96 - 105  per-core local interrupts (timers, mailboxes, ...)
 */
#define INT_GPU(n)          (n)
#define INT_AUX             INT_GPU(29)
#define INT_PL011           INT_GPU(57)
#define INT_BASIC(n)        (64 + (n))
#define INT_LOCAL(n)        (96 + (n))
#define INT_CNTPSIRQ        INT_LOCAL(0)
#define INT_CNTPNSIRQ       INT_LOCAL(1)
#define INT_CNTHPIRQ        INT_LOCAL(2)
#define INT_CNTVIRQ         INT_LOCAL(3)
#define INT_MAILBOX0        INT_LOCAL(4)
#define INT_LOCAL_GPU       INT_LOCAL(8)
#define BCM_NUM_INTS        (96 + 10)

void bcm28xx_intc_init(void);
void bcm28xx_intc_init_percpu(void);
/* set bits in mailbox 0 of the given cpu; used for inter-processor interrupts */
void bcm28xx_send_ipi(unsigned int cpu, unsigned int bit);
