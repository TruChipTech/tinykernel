/* TinyKernel - multiprocessor support */
#pragma once

#include <tk/types.h>
#include <arch.h>

typedef uint32_t mp_cpu_mask_t;

extern volatile mp_cpu_mask_t mp_online_mask;

static inline bool mp_is_cpu_online(uint cpu) { return (mp_online_mask >> cpu) & 1; }
static inline uint mp_num_online(void) { return (uint)__builtin_popcount(mp_online_mask); }

void mp_set_cpu_online(uint cpu);
/* ask the given cpus to reschedule */
void mp_reschedule(mp_cpu_mask_t mask);
/* called by arch IPI handlers (interrupt context) */
void mp_ipi_reschedule_handler(void);
void mp_ipi_halt_handler(void) __NO_RETURN;
/* stop all other cpus (panic/halt path) */
void mp_halt_others(void);
