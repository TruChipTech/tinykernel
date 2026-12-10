/*
 * TinyKernel - threads and scheduler
 *
 * A fixed priority, preemptive, round-robin scheduler:
 *   - 32 priority levels, one run queue per level plus a bitmap
 *   - one global scheduler lock (sched_lock) protects all thread state,
 *     the run queues, every wait queue and the timeout queue
 *   - sleeping and blocking-with-timeout are handled by the scheduler's own
 *     deadline queue under that same lock, so a timeout can never race with
 *     a wakeup
 *   - the kernel is tickless when idle: the hardware timer is programmed
 *     for the next deadline only
 *   - a reschedule requested from interrupt context (or with interrupts
 *     disabled) is deferred through a per-cpu flag and honoured at interrupt
 *     exit / when interrupts are re-enabled.  Wakeup functions therefore
 *     never need a "reschedule" argument and are all interrupt safe.
 */
#include <kernel/thread.h>
#include <kernel/timer.h>
#include <kernel/mutex.h>
#include <kernel/mp.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <platform.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define STACK_CANARY ((uintptr_t)0x5441434B544E4B21ULL) /* "TACKTNK!" */
#define STACK_FILL 0x99

struct percpu {
    thread_t *idle_thread;
    thread_t idle_thread_struct;
    volatile bool need_resched;
    bool quantum_expired;
    unsigned int irq_depth;
    int cur_priority;
    tk_time_t quantum_deadline;
};

static struct percpu percpu[SMP_MAX_CPUS];

spin_lock_t sched_lock = SPIN_LOCK_INITIAL_VALUE;
struct sched_stats sched_stats;

static struct list_node thread_list = LIST_INITIAL_VALUE(thread_list);
static struct list_node run_queue[NUM_PRIORITIES];
static uint32_t run_queue_bitmap;
static struct list_node sleep_queue = LIST_INITIAL_VALUE(sleep_queue);
static struct list_node dead_list = LIST_INITIAL_VALUE(dead_list);
static mp_cpu_mask_t idle_cpus;
static bool threading_up;

tk_time_t current_time(void) {
    return platform_current_time();
}

/* ------------------------------------------------------------------------
 * run queues
 */
static void rq_insert_head(thread_t *t) {
    DEBUG_ASSERT(!list_in_list(&t->queue_node));
    list_add_head(&run_queue[t->priority], &t->queue_node);
    run_queue_bitmap |= (1u << t->priority);
}

static void rq_insert_tail(thread_t *t) {
    DEBUG_ASSERT(!list_in_list(&t->queue_node));
    list_add_tail(&run_queue[t->priority], &t->queue_node);
    run_queue_bitmap |= (1u << t->priority);
}

static void rq_remove(thread_t *t) {
    list_delete(&t->queue_node);
    if (list_is_empty(&run_queue[t->priority]))
        run_queue_bitmap &= ~(1u << t->priority);
}

static inline bool thread_can_run_on(const thread_t *t, uint cpu) {
    return t->pinned_cpu < 0 || t->pinned_cpu == (int)cpu;
}

/* highest priority ready thread that may run on 'cpu', or its idle thread */
static thread_t *rq_pick(uint cpu) {
    uint32_t bm = run_queue_bitmap;
    while (bm) {
        int p = 31 - __builtin_clz(bm);
        thread_t *t;
        list_for_every_entry(&run_queue[p], t, thread_t, queue_node) {
            if (thread_can_run_on(t, cpu)) {
                rq_remove(t);
                return t;
            }
        }
        bm &= ~(1u << p);
    }
    return percpu[cpu].idle_thread;
}

/* ------------------------------------------------------------------------
 * timeout queue (sorted by deadline)
 */
static void sleepq_insert(thread_t *t) {
    thread_t *e;
    list_for_every_entry(&sleep_queue, e, thread_t, timeout_node) {
        if (e->wake_deadline > t->wake_deadline) {
            list_add_before(&e->timeout_node, &t->timeout_node);
            return;
        }
    }
    list_add_tail(&sleep_queue, &t->timeout_node);
}

static tk_time_t deadline_after(tk_time_t delay) {
    tk_time_t now = current_time();
    return (delay > INFINITE_TIME - 1 - now) ? INFINITE_TIME - 1 : now + delay;
}

/* program this cpu's timer.  sched_lock held. */
static void timer_rearm_locked(void) {
    tk_time_t d = percpu[arch_curr_cpu_num()].quantum_deadline;
    thread_t *t = list_peek_head_type(&sleep_queue, thread_t, timeout_node);
    if (t && t->wake_deadline < d)
        d = t->wake_deadline;
    tk_time_t td = timer_queue_next_deadline();
    if (td < d)
        d = td;
    if (d == INFINITE_TIME)
        platform_timer_cancel();
    else
        platform_timer_set_oneshot(d);
}

void sched_timer_rearm(void) {
    THREAD_LOCK(state);
    timer_rearm_locked();
    spin_unlock(&sched_lock);
    if (!state)
        arch_enable_ints();
}

/* ------------------------------------------------------------------------
 * core
 */
static void stack_check(thread_t *t) {
    if (t->stack && unlikely(*(uintptr_t *)t->stack != STACK_CANARY))
        panic("stack overflow in thread '%s' (stack %p, size %lu)\n", t->name, t->stack,
              (unsigned long)t->stack_size);
}

/*
 * Pick the next thread and switch to it.  The current thread must already
 * be in its new state (and queued, if it is READY).  sched_lock held.
 */
static void sched_resched(void) {
    thread_t *cur = get_current_thread();
    uint cpu = arch_curr_cpu_num();
    struct percpu *pc = &percpu[cpu];

    DEBUG_ASSERT(arch_ints_disabled());
    DEBUG_ASSERT(cur->state != THREAD_RUNNING);

    pc->need_resched = false;
    thread_t *next = rq_pick(cpu);
    next->state = THREAD_RUNNING;

    tk_time_t now = current_time();
    if (next == cur) {
        if (cur->flags & THREAD_FLAG_IDLE)
            idle_cpus |= (1u << cpu); /* woken for nothing: still idle */
        if (pc->quantum_expired) {
            pc->quantum_expired = false;
            pc->quantum_deadline = (cur->flags & THREAD_FLAG_IDLE) ? INFINITE_TIME : now + THREAD_QUANTUM_NS;
            timer_rearm_locked();
        }
        return;
    }

    stack_check(cur);
    cur->runtime += now - cur->last_started;
    next->last_started = now;
    cur->curr_cpu = -1;
    next->curr_cpu = (int)cpu;
    pc->cur_priority = next->priority;
    pc->quantum_expired = false;
    if (next->flags & THREAD_FLAG_IDLE) {
        idle_cpus |= (1u << cpu);
        pc->quantum_deadline = INFINITE_TIME;
    } else {
        idle_cpus &= ~(1u << cpu);
        pc->quantum_deadline = now + THREAD_QUANTUM_NS;
    }
    sched_stats.context_switches++;
#if WITH_SMP
    /* more work is waiting and somebody is idle: pass it on */
    if (run_queue_bitmap && idle_cpus && !(next->flags & THREAD_FLAG_IDLE)) {
        thread_t *w = list_peek_head_type(&run_queue[31 - __builtin_clz(run_queue_bitmap)], thread_t, queue_node);
        mp_cpu_mask_t m = idle_cpus & mp_online_mask & ~(1u << cpu);
        if (w->pinned_cpu >= 0)
            m &= (1u << w->pinned_cpu);
        if (m) {
            uint target = (uint)__builtin_ctz(m);
            idle_cpus &= ~(1u << target);
            mp_reschedule(1u << target);
        }
    }
#endif

    arch_set_current_thread(next);
    timer_rearm_locked();
    arch_context_switch(cur, next);
}

/* a thread became ready: decide who should run it.  sched_lock held. */
static void sched_kick(thread_t *t) {
    uint cpu = arch_curr_cpu_num();

    if (thread_can_run_on(t, cpu) && t->priority > percpu[cpu].cur_priority) {
        percpu[cpu].need_resched = true;
        return;
    }
#if WITH_SMP
    mp_cpu_mask_t cand = mp_online_mask & ~(1u << cpu);
    if (t->pinned_cpu >= 0)
        cand &= (1u << t->pinned_cpu);
    mp_cpu_mask_t idle = cand & idle_cpus;
    if (idle) {
        uint target = (uint)__builtin_ctz(idle);
        idle_cpus &= ~(1u << target);
        mp_reschedule(1u << target);
        return;
    }
    int best = -1, best_prio = t->priority;
    for (uint i = 0; i < SMP_MAX_CPUS; i++) {
        if ((cand & (1u << i)) && percpu[i].cur_priority < best_prio) {
            best = (int)i;
            best_prio = percpu[i].cur_priority;
        }
    }
    if (best >= 0)
        mp_reschedule(1u << best);
#endif
}

/* make a thread runnable.  sched_lock held. */
static void sched_unblock(thread_t *t) {
    t->state = THREAD_READY;
    rq_insert_tail(t);
    sched_kick(t);
}

/* interrupt context: make sure the scheduler runs at interrupt exit */
void sched_request_resched(void);
void sched_request_resched(void) {
    percpu[arch_curr_cpu_num()].need_resched = true;
}

void sched_preempt_check(void) {
    /* racy read is fine: a stale 'true' only costs a pass through the scheduler */
    if (unlikely(percpu[arch_curr_cpu_num()].need_resched) && threading_up && !tk_in_irq())
        thread_preempt();
}

void thread_preempt(void) {
    spin_lock_saved_state_t state = arch_interrupt_save();
    spin_lock(&sched_lock);

    thread_t *cur = get_current_thread();
    struct percpu *pc = &percpu[arch_curr_cpu_num()];
    sched_stats.preempts++;
    cur->state = THREAD_READY;
    if (!(cur->flags & THREAD_FLAG_IDLE)) {
        /* out of time: back of the line; preempted early: keep our turn */
        if (pc->quantum_expired)
            rq_insert_tail(cur);
        else
            rq_insert_head(cur);
    }
    sched_resched();

    spin_unlock(&sched_lock);
    if (!state)
        arch_enable_ints();
}

void thread_yield(void) {
    spin_lock_saved_state_t state = arch_interrupt_save();
    spin_lock(&sched_lock);

    thread_t *cur = get_current_thread();
    cur->state = THREAD_READY;
    if (!(cur->flags & THREAD_FLAG_IDLE))
        rq_insert_tail(cur);
    percpu[arch_curr_cpu_num()].quantum_expired = true; /* fresh slice if we keep running */
    sched_resched();

    spin_unlock(&sched_lock);
    if (!state)
        arch_enable_ints();
}

void sched_change_priority(thread_t *t, int priority) {
    if (t->priority == priority)
        return;
    switch (t->state) {
        case THREAD_READY:
            rq_remove(t);
            t->priority = priority;
            rq_insert_tail(t);
            sched_kick(t);
            break;
        case THREAD_BLOCKED: {
            /* keep the wait queue priority ordered */
            wait_queue_t *wq = t->blocking_wait_queue;
            list_delete(&t->queue_node);
            t->priority = priority;
            thread_t *e;
            bool done = false;
            list_for_every_entry(&wq->list, e, thread_t, queue_node) {
                if (e->priority < priority) {
                    list_add_before(&e->queue_node, &t->queue_node);
                    done = true;
                    break;
                }
            }
            if (!done)
                list_add_tail(&wq->list, &t->queue_node);
            break;
        }
        case THREAD_RUNNING: {
            int old = t->priority;
            t->priority = priority;
            if (t->curr_cpu >= 0) {
                percpu[t->curr_cpu].cur_priority = priority;
                /* lowered: someone more important may be ready now */
                if (priority < old && (run_queue_bitmap >> priority) > 1) {
                    if (t->curr_cpu == (int)arch_curr_cpu_num())
                        percpu[t->curr_cpu].need_resched = true;
#if WITH_SMP
                    else
                        mp_reschedule(1u << t->curr_cpu);
#endif
                }
            }
            break;
        }
        default:
            t->priority = priority;
            break;
    }
}

/* effective priority = max(base, highest waiter on any mutex we hold) */
static int thread_pi_priority(thread_t *t) {
    int p = t->base_priority;
    mutex_t *m;
    list_for_every_entry(&t->held_mutexes, m, mutex_t, held_node) {
        thread_t *w = wait_queue_peek(&m->wait);
        if (w && w->priority > p)
            p = w->priority;
    }
    return p;
}

/* re-evaluate t's priority and follow the chain of mutex holders. lock held */
void thread_pi_propagate(thread_t *t) {
    for (int depth = 0; t && depth < 16; depth++) {
        int p = thread_pi_priority(t);
        if (p == t->priority)
            break;
        sched_change_priority(t, p);
        t = t->blocked_mutex ? t->blocked_mutex->holder : NULL;
    }
}

void thread_set_priority(thread_t *t, int priority) {
    if (priority < LOWEST_PRIORITY)
        priority = LOWEST_PRIORITY;
    if (priority > HIGHEST_PRIORITY)
        priority = HIGHEST_PRIORITY;
    THREAD_LOCK(state);
    t->base_priority = priority;
    thread_pi_propagate(t);
    /* a waiter's priority changed: the mutex holder may need (un)boosting */
    if (t->blocked_mutex && t->blocked_mutex->holder)
        thread_pi_propagate(t->blocked_mutex->holder);
    THREAD_UNLOCK(state);
}

void thread_set_pinned_cpu(thread_t *t, int cpu) {
    THREAD_LOCK(state);
    t->pinned_cpu = (cpu >= 0 && cpu < SMP_MAX_CPUS) ? cpu : -1;
    THREAD_UNLOCK(state);
    /* if it is us and we are on the wrong cpu, move now */
    if (t == get_current_thread())
        thread_yield();
}

void thread_set_name(thread_t *t, const char *name) {
    strlcpy(t->name, name, sizeof(t->name));
}

/* ------------------------------------------------------------------------
 * creation / exit
 */
static void init_thread_struct(thread_t *t, const char *name) {
    memset(t, 0, sizeof(*t));
    t->magic = THREAD_MAGIC;
    strlcpy(t->name, name, sizeof(t->name));
    wait_queue_init(&t->retcode_wait_queue);
    list_initialize(&t->held_mutexes);
    t->curr_cpu = -1;
    t->pinned_cpu = -1;
}

thread_t *thread_create_etc(thread_t *t, const char *name, thread_start_routine entry, void *arg,
                            int priority, void *stack, size_t stack_size) {
    unsigned int flags = 0;

    thread_reap();

    if (!t) {
        t = malloc(sizeof(thread_t));
        if (!t)
            return NULL;
        flags |= THREAD_FLAG_FREE_STRUCT;
    }
    init_thread_struct(t, name);

    if (priority < LOWEST_PRIORITY)
        priority = LOWEST_PRIORITY;
    if (priority > HIGHEST_PRIORITY)
        priority = HIGHEST_PRIORITY;
    t->priority = t->base_priority = priority;
    t->entry = entry;
    t->arg = arg;
    t->state = THREAD_SUSPENDED;

    if (!stack) {
        if (stack_size == 0)
            stack_size = DEFAULT_STACK_SIZE;
        stack_size = ROUNDUP(stack_size, 16);
        stack = malloc(stack_size);
        if (!stack) {
            if (flags & THREAD_FLAG_FREE_STRUCT)
                free(t);
            return NULL;
        }
        flags |= THREAD_FLAG_FREE_STACK;
    }
    t->stack = stack;
    t->stack_size = stack_size;
    t->flags = flags;
#if TK_DEBUGLEVEL > 0
    memset(stack, STACK_FILL, stack_size);
#endif
    *(uintptr_t *)stack = STACK_CANARY;

    arch_thread_initialize(t);

    THREAD_LOCK(state);
    list_add_tail(&thread_list, &t->thread_list_node);
    THREAD_UNLOCK(state);
    return t;
}

thread_t *thread_create(const char *name, thread_start_routine entry, void *arg, int priority,
                        size_t stack_size) {
    return thread_create_etc(NULL, name, entry, arg, priority, NULL, stack_size);
}

status_t thread_resume(thread_t *t) {
    ASSERT(t->magic == THREAD_MAGIC);
    status_t ret = ERR_NOT_SUSPENDED;
    THREAD_LOCK(state);
    if (t->state == THREAD_SUSPENDED) {
        sched_unblock(t);
        ret = NO_ERROR;
    }
    THREAD_UNLOCK(state);
    return ret;
}

status_t thread_detach_and_resume(thread_t *t) {
    status_t err = thread_detach(t);
    if (err < 0)
        return err;
    return thread_resume(t);
}

/* first code executed by every new thread; entered with sched_lock held */
void thread_entry_trampoline(void) {
    spin_unlock(&sched_lock);
    arch_enable_ints();
    thread_t *t = get_current_thread();
    int ret = t->entry(t->arg);
    thread_exit(ret);
}

static void thread_free(thread_t *t) {
    unsigned int flags = t->flags;
    t->magic = 0;
    if (flags & THREAD_FLAG_FREE_STACK)
        free(t->stack);
    if (flags & THREAD_FLAG_FREE_STRUCT)
        free(t);
}

void thread_exit(int retcode) {
    thread_t *cur = get_current_thread();
    ASSERT(cur->magic == THREAD_MAGIC);
    ASSERT(!(cur->flags & THREAD_FLAG_IDLE));
    ASSERT(!tk_in_irq());
    if (!list_is_empty(&cur->held_mutexes))
        panic("thread '%s' exiting while holding a mutex\n", cur->name);

    arch_disable_ints();
    spin_lock(&sched_lock);
    cur->state = THREAD_DEATH;
    cur->retcode = retcode;
    if (cur->flags & THREAD_FLAG_DETACHED) {
        /* nobody will join us: queue for the reaper */
        list_delete(&cur->thread_list_node);
        list_add_tail(&dead_list, &cur->queue_node);
    } else {
        wait_queue_wake_all(&cur->retcode_wait_queue, NO_ERROR);
    }
    sched_resched();
    panic("thread_exit: dead thread rescheduled\n");
}

void thread_reap(void) {
    if (tk_in_irq())
        return;
    for (;;) {
        THREAD_LOCK(state);
        thread_t *t = list_remove_head_type(&dead_list, thread_t, queue_node);
        THREAD_UNLOCK(state);
        if (!t)
            break;
        thread_free(t);
    }
}

status_t thread_join(thread_t *t, int *retcode, tk_time_t timeout) {
    ASSERT(t->magic == THREAD_MAGIC);
    ASSERT(t != get_current_thread());

    THREAD_LOCK(state);
    if (t->flags & THREAD_FLAG_DETACHED) {
        THREAD_UNLOCK(state);
        return ERR_BAD_STATE;
    }
    if (t->state != THREAD_DEATH) {
        status_t err = wait_queue_block(&t->retcode_wait_queue, timeout);
        if (err < 0) {
            THREAD_UNLOCK(state);
            return err;
        }
    }
    DEBUG_ASSERT(t->state == THREAD_DEATH);
    if (retcode)
        *retcode = t->retcode;
    list_delete(&t->thread_list_node);
    THREAD_UNLOCK(state);

    thread_free(t);
    return NO_ERROR;
}

status_t thread_detach(thread_t *t) {
    ASSERT(t->magic == THREAD_MAGIC);
    THREAD_LOCK(state);
    /* anyone already joining gets an error */
    wait_queue_wake_all(&t->retcode_wait_queue, ERR_BAD_STATE);
    if (t->state == THREAD_DEATH) {
        /* already gone: clean up right now */
        list_delete(&t->thread_list_node);
        THREAD_UNLOCK(state);
        thread_free(t);
        return NO_ERROR;
    }
    t->flags |= THREAD_FLAG_DETACHED;
    THREAD_UNLOCK(state);
    return NO_ERROR;
}

void thread_sleep(tk_time_t delay) {
    thread_t *cur = get_current_thread();
    ASSERT(!tk_in_irq());
    ASSERT(!(cur->flags & THREAD_FLAG_IDLE));
    if (delay == 0) {
        thread_yield();
        return;
    }
    THREAD_LOCK(state);
    cur->wake_deadline = deadline_after(delay);
    cur->state = THREAD_SLEEPING;
    sleepq_insert(cur);
    sched_resched();
    THREAD_UNLOCK(state);
}

/* ------------------------------------------------------------------------
 * wait queues
 */
void wait_queue_init(wait_queue_t *wait) {
    wait->magic = WAIT_QUEUE_MAGIC;
    list_initialize(&wait->list);
    wait->count = 0;
}

void wait_queue_destroy(wait_queue_t *wait) {
    THREAD_LOCK(state);
    wait_queue_wake_all(wait, ERR_OBJECT_DESTROYED);
    wait->magic = 0;
    THREAD_UNLOCK(state);
}

thread_t *wait_queue_peek(wait_queue_t *wait) {
    return list_peek_head_type(&wait->list, thread_t, queue_node);
}

status_t wait_queue_block(wait_queue_t *wait, tk_time_t timeout) {
    thread_t *cur = get_current_thread();

    ASSERT(wait->magic == WAIT_QUEUE_MAGIC);
    ASSERT(cur->state == THREAD_RUNNING);
    if (timeout == 0)
        return ERR_TIMED_OUT;
    if (unlikely(tk_in_irq()))
        panic("blocking call from interrupt context\n");
    if (unlikely(cur->flags & THREAD_FLAG_IDLE))
        panic("idle thread tried to block\n");

    /* insert in priority order, behind threads of equal priority */
    thread_t *e;
    bool done = false;
    list_for_every_entry(&wait->list, e, thread_t, queue_node) {
        if (e->priority < cur->priority) {
            list_add_before(&e->queue_node, &cur->queue_node);
            done = true;
            break;
        }
    }
    if (!done)
        list_add_tail(&wait->list, &cur->queue_node);
    wait->count++;
    cur->state = THREAD_BLOCKED;
    cur->blocking_wait_queue = wait;
    cur->wait_queue_block_ret = NO_ERROR;
    if (timeout != INFINITE_TIME) {
        cur->wake_deadline = deadline_after(timeout);
        sleepq_insert(cur);
    }

    sched_resched();

    return cur->wait_queue_block_ret;
}

static void wait_queue_dequeue(thread_t *t, status_t err) {
    wait_queue_t *wait = t->blocking_wait_queue;
    list_delete(&t->queue_node);
    wait->count--;
    t->blocking_wait_queue = NULL;
    t->wait_queue_block_ret = err;
    if (list_in_list(&t->timeout_node))
        list_delete(&t->timeout_node);
}

int wait_queue_wake_one(wait_queue_t *wait, status_t wait_queue_error) {
    ASSERT(wait->magic == WAIT_QUEUE_MAGIC);
    thread_t *t = wait_queue_peek(wait);
    if (!t)
        return 0;
    wait_queue_dequeue(t, wait_queue_error);
    sched_unblock(t);
    return 1;
}

int wait_queue_wake_all(wait_queue_t *wait, status_t wait_queue_error) {
    int n = 0;
    while (wait_queue_wake_one(wait, wait_queue_error))
        n++;
    return n;
}

status_t thread_unblock_from_wait_queue(thread_t *t, status_t wait_queue_error) {
    if (t->state != THREAD_BLOCKED)
        return ERR_NOT_BLOCKED;
    wait_queue_dequeue(t, wait_queue_error);
    sched_unblock(t);
    return NO_ERROR;
}

/* ------------------------------------------------------------------------
 * timer tick (interrupt context)
 */
void sched_timer_tick(tk_time_t now) {
    spin_lock(&sched_lock);

    thread_t *t;
    while ((t = list_peek_head_type(&sleep_queue, thread_t, timeout_node)) && t->wake_deadline <= now) {
        if (t->state == THREAD_BLOCKED) {
            struct mutex *m = t->blocked_mutex;
            t->blocked_mutex = NULL;
            wait_queue_dequeue(t, ERR_TIMED_OUT);
            sched_unblock(t);
            /* a timed out mutex waiter no longer lends its priority */
            if (m && m->holder)
                thread_pi_propagate(m->holder);
        } else {
            DEBUG_ASSERT(t->state == THREAD_SLEEPING);
            list_delete(&t->timeout_node);
            sched_unblock(t);
        }
    }

    struct percpu *pc = &percpu[arch_curr_cpu_num()];
    if (now >= pc->quantum_deadline) {
        thread_t *cur = get_current_thread();
        if ((run_queue_bitmap >> cur->priority) != 0) {
            /* someone of equal or higher priority is waiting */
            pc->need_resched = true;
            pc->quantum_expired = true;
            pc->quantum_deadline = INFINITE_TIME;
        } else {
            pc->quantum_deadline = now + THREAD_QUANTUM_NS;
        }
    }
    timer_rearm_locked();

    spin_unlock(&sched_lock);
}

/* ------------------------------------------------------------------------
 * interrupt bookkeeping
 */
void tk_irq_enter(void) {
    percpu[arch_curr_cpu_num()].irq_depth++;
    sched_stats.irqs++;
}

bool tk_irq_exit(void) {
    struct percpu *pc = &percpu[arch_curr_cpu_num()];
    pc->irq_depth--;
    return pc->irq_depth == 0 && pc->need_resched && threading_up;
}

bool tk_in_irq(void) {
    spin_lock_saved_state_t s = arch_ints_disabled();
    arch_disable_ints();
    bool in = percpu[arch_curr_cpu_num()].irq_depth != 0;
    if (!s)
        arch_enable_ints();
    return in;
}

/* ------------------------------------------------------------------------
 * init / idle
 */
static void setup_idle_thread(uint cpu) {
    struct percpu *pc = &percpu[cpu];
    thread_t *t = &pc->idle_thread_struct;
    char name[16];
    snprintf(name, sizeof(name), "idle %u", cpu);
    init_thread_struct(t, name);
    /* runs at top priority until it becomes the idle thread */
    t->priority = t->base_priority = HIGHEST_PRIORITY;
    t->state = THREAD_RUNNING;
    t->flags = THREAD_FLAG_DETACHED;
    t->curr_cpu = (int)cpu;
    t->pinned_cpu = (int)cpu;
    t->last_started = 0;
    pc->idle_thread = t;
    pc->cur_priority = HIGHEST_PRIORITY;
    pc->quantum_deadline = INFINITE_TIME;
    arch_set_current_thread(t);
}

void thread_init_early(void) {
    for (int i = 0; i < NUM_PRIORITIES; i++)
        list_initialize(&run_queue[i]);
    setup_idle_thread(0);
    list_add_tail(&thread_list, &percpu[0].idle_thread_struct.thread_list_node);
    mp_set_cpu_online(0);
}

void thread_become_idle(void) {
    thread_t *t = get_current_thread();

    arch_disable_ints();
    spin_lock(&sched_lock);
    t->flags |= THREAD_FLAG_IDLE;
    t->priority = t->base_priority = IDLE_PRIORITY;
    percpu[arch_curr_cpu_num()].cur_priority = IDLE_PRIORITY;
    idle_cpus |= (1u << arch_curr_cpu_num());
    threading_up = true;
    t->state = THREAD_READY;
    sched_resched();
    spin_unlock(&sched_lock);
    arch_enable_ints();

    for (;;)
        arch_idle();
}

#if WITH_SMP
/* called on a secondary cpu, on its own boot stack, interrupts disabled */
void thread_secondary_cpu_entry(void) {
    uint cpu = arch_curr_cpu_num();

    spin_lock(&sched_lock);
    setup_idle_thread(cpu);
    percpu[cpu].idle_thread_struct.last_started = current_time();
    list_add_tail(&thread_list, &percpu[cpu].idle_thread_struct.thread_list_node);
    spin_unlock(&sched_lock);
    mp_set_cpu_online(cpu);
    dprintf(INFO, "cpu %u online\n", cpu);

    thread_become_idle();
}
#endif

/* ------------------------------------------------------------------------
 * debug
 */
size_t thread_stack_used(thread_t *t) {
#if TK_DEBUGLEVEL > 0
    if (!t->stack)
        return 0;
    const uint8_t *s = t->stack;
    size_t i = sizeof(uintptr_t); /* skip the canary */
    while (i < t->stack_size && s[i] == STACK_FILL)
        i++;
    return t->stack_size - i;
#else
    return 0;
#endif
}

static const char *thread_state_to_str(enum thread_state state) {
    switch (state) {
        case THREAD_SUSPENDED: return "susp";
        case THREAD_READY:     return "rdy";
        case THREAD_RUNNING:   return "run";
        case THREAD_BLOCKED:   return "blok";
        case THREAD_SLEEPING:  return "slep";
        case THREAD_DEATH:     return "dead";
        default:               return "?";
    }
}

void dump_thread(thread_t *t) {
    tk_time_t rt = t->runtime;
    if (t->state == THREAD_RUNNING)
        rt += current_time() - t->last_started;
    printf("%-18s %-4s %3d %3d  %3d %3d  %6lu/%-6lu %10llu  %p\n", t->name,
           thread_state_to_str(t->state), t->priority, t->base_priority, t->curr_cpu, t->pinned_cpu,
           (unsigned long)thread_stack_used(t), (unsigned long)t->stack_size,
           (unsigned long long)(rt / 1000000ULL), t);
}

void dump_all_threads(void) {
    thread_t *t;
    printf("%-18s %-4s %3s %3s  %3s %3s  %13s %10s  %s\n", "name", "stat", "pri", "bas", "cpu", "pin",
           "stack used/sz", "cpu ms", "ptr");
    /* best effort without the lock when panicking */
    spin_lock_saved_state_t state = arch_interrupt_save();
    if (!tk_panicking)
        spin_lock(&sched_lock);
    list_for_every_entry(&thread_list, t, thread_t, thread_list_node) {
        if (t->magic != THREAD_MAGIC) {
            printf("bad magic on thread struct %p, aborting.\n", t);
            break;
        }
        dump_thread(t);
    }
    if (!tk_panicking)
        spin_unlock(&sched_lock);
    if (!state)
        arch_enable_ints();
}
