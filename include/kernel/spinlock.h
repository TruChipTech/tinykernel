/* TinyKernel - spinlocks.  On uniprocessor builds they only mask interrupts. */
#pragma once

#include <tk/compiler.h>
#include <tk/types.h>
#include <arch.h>

typedef struct spin_lock {
#if WITH_SMP
    volatile unsigned int value;
#else
    unsigned char unused;
#endif
} spin_lock_t;

typedef bool spin_lock_saved_state_t;

#define SPIN_LOCK_INITIAL_VALUE { 0 }

static inline void spin_lock_init(spin_lock_t *lock) {
#if WITH_SMP
    lock->value = 0;
#endif
}

/* interrupts must already be disabled */
static inline void spin_lock(spin_lock_t *lock) {
#if WITH_SMP
    while (__atomic_exchange_n(&lock->value, 1, __ATOMIC_ACQUIRE)) {
        while (__atomic_load_n(&lock->value, __ATOMIC_RELAXED))
            arch_spinloop_pause();
    }
#endif
}

static inline bool spin_trylock(spin_lock_t *lock) {
#if WITH_SMP
    return __atomic_exchange_n(&lock->value, 1, __ATOMIC_ACQUIRE) == 0;
#else
    return true;
#endif
}

static inline void spin_unlock(spin_lock_t *lock) {
#if WITH_SMP
    __atomic_store_n(&lock->value, 0, __ATOMIC_RELEASE);
#endif
}

/* called when interrupts get re-enabled: honours a pending reschedule */
void sched_preempt_check(void);

static inline spin_lock_saved_state_t arch_interrupt_save(void) {
    bool were_disabled = arch_ints_disabled();
    arch_disable_ints();
    return were_disabled;
}

static inline void arch_interrupt_restore(spin_lock_saved_state_t were_disabled) {
    if (!were_disabled) {
        arch_enable_ints();
        sched_preempt_check();
    }
}

#define spin_lock_irqsave(lock, state) \
    do { (state) = arch_interrupt_save(); spin_lock(lock); } while (0)
#define spin_unlock_irqrestore(lock, state) \
    do { spin_unlock(lock); arch_interrupt_restore(state); } while (0)
