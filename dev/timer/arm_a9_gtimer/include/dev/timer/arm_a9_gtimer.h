/* TinyKernel - Cortex-A9 MPCore global timer */
#pragma once
#include <tk/types.h>

#define ARM_A9_GTIMER_INT 27   /* PPI */

/* boot cpu; base = PERIPHBASE + 0x200, hz = the timer's input clock (PERIPHCLK) */
void arm_a9_gtimer_init(uintptr_t base, unsigned int irq, uint32_t hz);
void arm_a9_gtimer_init_percpu(void);
