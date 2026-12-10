/* TinyKernel - ARM generic timer (virtual timer) */
#pragma once
#include <tk/types.h>

/* boot cpu; 'irq' is the virtual timer PPI; freq_override 0 = use CNTFRQ */
void arm_generic_timer_init(unsigned int irq, uint32_t freq_override);
void arm_generic_timer_init_percpu(void);
