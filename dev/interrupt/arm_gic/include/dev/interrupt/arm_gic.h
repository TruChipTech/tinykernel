/* TinyKernel - ARM Generic Interrupt Controller v2 */
#pragma once
#include <tk/types.h>

#define GIC_SGI_BASE 0
#define GIC_PPI_BASE 16
#define GIC_SPI_BASE 32

/* boot cpu: distributor + its cpu interface */
void arm_gic_init(uintptr_t dist_base, uintptr_t cpu_base);
/* each secondary cpu: its own cpu interface */
void arm_gic_init_percpu(void);
/* raise software generated interrupt 'sgi' (0-15) on the cpus in 'cpu_mask' */
void arm_gic_send_sgi(unsigned int sgi, uint32_t cpu_mask);
