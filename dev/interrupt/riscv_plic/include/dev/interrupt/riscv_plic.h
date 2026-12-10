/* TinyKernel - RISC-V Platform Level Interrupt Controller */
#pragma once
#include <tk/types.h>

/* boot cpu, before any per-cpu init; num_irqs = highest source number + 1 */
void riscv_plic_init(uintptr_t base, unsigned int num_irqs);
/*
 * Each cpu (including the boot cpu), on itself: 'context' is the PLIC
 * context of the calling hart for the privilege mode the kernel runs in.
 * The hart -> context mapping is a property of the SoC.
 */
void riscv_plic_init_percpu(unsigned int context);
