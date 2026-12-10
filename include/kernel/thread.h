/* TinyKernel - threads and the scheduler */
#pragma once

#include <tk/compiler.h>
#include <tk/list.h>
#include <tk/types.h>
#include <arch.h>
#include <arch/arch_thread.h>
#include <kernel/spinlock.h>
#include <kernel/wait.h>

enum thread_state {
    THREAD_SUSPENDED = 0,
    THREAD_READY,
    THREAD_RUNNING,
    THREAD_BLOCKED,
    THREAD_SLEEPING,
    THREAD_DEATH,
};

typedef int (*thread_start_routine)(void *arg);

#define THREAD_FLAG_DETACHED      (1 << 0)
#define THREAD_FLAG_FREE_STACK    (1 << 1)
#define THREAD_FLAG_FREE_STRUCT   (1 << 2)
#define THREAD_FLAG_IDLE          (1 << 3)

#define THREAD_MAGIC 0x74687264 /* 'thrd' */
#define THREAD_NAME_LENGTH 20
#define THREAD_MAX_TLS 4

/* priorities: higher number = more important */
#define NUM_PRIORITIES   32
#define IDLE_PRIORITY    0
#define LOWEST_PRIORITY  1
#define LOW_PRIORITY     8
#define DEFAULT_PRIORITY 16
#define HIGH_PRIORITY    24
#define HIGHEST_PRIORITY 31
#define DPC_PRIORITY     (HIGH_PRIORITY + 4)

#ifndef DEFAULT_STACK_SIZE
#define DEFAULT_STACK_SIZE ARCH_DEFAULT_STACK_SIZE
#endif

/* length of a round-robin time slice */
#ifndef THREAD_QUANTUM_NS
#define THREAD_QUANTUM_NS TK_MSEC(10)
#endif

struct mutex;

typedef struct thread {
    uint32_t magic;
    struct list_node thread_list_node;
    struct list_node queue_node;      /* run queue, wait queue or dead list */
    struct list_node timeout_node;    /* sleep/timeout queue */

    int priority;                     /* effective (may be boosted by priority inheritance) */
    int base_priority;
    enum thread_state state;
    unsigned int flags;
    int curr_cpu;
    int pinned_cpu;                   /* -1 = any */

    /* blocking state */
    struct wait_queue *blocking_wait_queue;
    status_t wait_queue_block_ret;
    tk_time_t wake_deadline;
    struct mutex *blocked_mutex;      /* mutex this thread is waiting for */
    struct list_node held_mutexes;    /* mutexes this thread owns */

    struct arch_thread arch;

    void *stack;
    size_t stack_size;
    thread_start_routine entry;
    void *arg;

    int retcode;
    struct wait_queue retcode_wait_queue;

    /* accounting */
    tk_time_t runtime;
    tk_time_t last_started;

    uintptr_t tls[THREAD_MAX_TLS];
    char name[THREAD_NAME_LENGTH];
} thread_t;

/* ---- public API ---- */
thread_t *thread_create(const char *name, thread_start_routine entry, void *arg,
                        int priority, size_t stack_size);
/* 't' and/or 'stack' may be caller provided (static threads, no heap needed) */
thread_t *thread_create_etc(thread_t *t, const char *name, thread_start_routine entry, void *arg,
                            int priority, void *stack, size_t stack_size);
status_t thread_resume(thread_t *t);
void thread_exit(int retcode) __NO_RETURN;
status_t thread_join(thread_t *t, int *retcode, tk_time_t timeout);
status_t thread_detach(thread_t *t);
status_t thread_detach_and_resume(thread_t *t);

void thread_sleep(tk_time_t delay_ns);
static inline void thread_sleep_ms(uint32_t ms) { thread_sleep(TK_MSEC(ms)); }
void thread_yield(void);      /* give up the cpu to equal priority threads */
void thread_preempt(void);    /* reschedule, keeping our place in line */

void thread_set_priority(thread_t *t, int priority);
void thread_set_pinned_cpu(thread_t *t, int cpu);
void thread_set_name(thread_t *t, const char *name);

static inline thread_t *get_current_thread(void) { return arch_get_current_thread(); }

static inline uintptr_t tls_get(uint entry) { return get_current_thread()->tls[entry]; }
static inline uintptr_t tls_set(uint entry, uintptr_t val) {
    thread_t *t = get_current_thread();
    uintptr_t old = t->tls[entry];
    t->tls[entry] = val;
    return old;
}

void dump_thread(thread_t *t);
void dump_all_threads(void);
size_t thread_stack_used(thread_t *t);
/* free the resources of detached threads that have exited */
void thread_reap(void);

/* ---- current time ---- */
tk_time_t current_time(void);                 /* ns since boot */
static inline uint64_t current_time_ms(void) { return current_time() / 1000000ULL; }

/* ---- scheduler internals, used by kernel objects and arch code ---- */
extern spin_lock_t sched_lock;
#define THREAD_LOCK(state)   spin_lock_saved_state_t state; spin_lock_irqsave(&sched_lock, state)
#define THREAD_UNLOCK(state) spin_unlock_irqrestore(&sched_lock, state)

void thread_init_early(void);
void thread_become_idle(void) __NO_RETURN;
void thread_secondary_cpu_entry(void) __NO_RETURN;
void thread_entry_trampoline(void) __NO_RETURN;  /* first code run by a new thread */
void sched_change_priority(thread_t *t, int priority); /* effective priority; lock held */
/* recompute t's inherited priority and follow the chain of mutex holders; lock held */
void thread_pi_propagate(thread_t *t);

/* interrupt entry/exit bookkeeping, called by arch interrupt glue */
void tk_irq_enter(void);
bool tk_irq_exit(void);       /* true: caller should call thread_preempt() */
bool tk_in_irq(void);

/* statistics */
struct sched_stats {
    unsigned long context_switches;
    unsigned long preempts;
    unsigned long irqs;
    unsigned long timer_ticks;
};
extern struct sched_stats sched_stats;
