/* TinyKernel - ARM Power State Coordination Interface */
#pragma once
#include <tk/types.h>

#define PSCI_VERSION          0x84000000u
#define PSCI_CPU_ON_32        0x84000003u
#define PSCI_CPU_ON_64        0xC4000003u
#define PSCI_SYSTEM_OFF       0x84000008u
#define PSCI_SYSTEM_RESET     0x84000009u

/* use smc instead of hvc as the conduit */
void psci_set_conduit_smc(bool use_smc);
long psci_call(unsigned long fn, unsigned long a1, unsigned long a2, unsigned long a3);
long psci_cpu_on(unsigned long mpidr, uintptr_t entry, unsigned long context);
void psci_system_off(void);
void psci_system_reset(void);
