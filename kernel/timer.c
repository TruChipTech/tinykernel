/*
 * TinyKernel - kernel timers
 *
 * One global, deadline sorted queue.  Callbacks run in interrupt context
 * with no locks held, so they may set/cancel timers (including themselves)
 * and wake threads.
 */
#include <kernel/timer.h>
#include <kernel/thread.h>
#include <tk/debug.h>
#include <platform.h>

static struct list_node timer_queue = LIST_INITIAL_VALUE(timer_queue);
static spin_lock_t timer_lock = SPIN_LOCK_INITIAL_VALUE;

void timer_init(void) {
}

void timer_initialize(timer_t *t) {
    *t = (timer_t)TIMER_INITIAL_VALUE(*t);
}

static void insert_timer(timer_t *t) {
    timer_t *e;
    list_for_every_entry(&timer_queue, e, timer_t, node) {
        if (e->deadline > t->deadline) {
            list_add_before(&e->node, &t->node);
            return;
        }
    }
    list_add_tail(&timer_queue, &t->node);
}

static void timer_set(timer_t *t, tk_time_t delay, tk_time_t period, timer_callback cb, void *arg) {
    ASSERT(t->magic == TIMER_MAGIC);
    tk_time_t now = current_time();

    spin_lock_saved_state_t state = arch_interrupt_save();
    spin_lock(&timer_lock);
    if (list_in_list(&t->node))
        list_delete(&t->node);
    t->deadline = (delay > INFINITE_TIME - 1 - now) ? INFINITE_TIME - 1 : now + delay;
    t->period = period;
    t->callback = cb;
    t->arg = arg;
    t->cancelled = false;
    insert_timer(t);
    spin_unlock(&timer_lock);
    /* this cpu takes responsibility for the new deadline */
    sched_timer_rearm();
    arch_interrupt_restore(state);
}

void timer_set_oneshot(timer_t *t, tk_time_t delay, timer_callback cb, void *arg) {
    timer_set(t, delay, 0, cb, arg);
}

void timer_set_periodic(timer_t *t, tk_time_t period, timer_callback cb, void *arg) {
    if (period == 0)
        period = 1;
    timer_set(t, period, period, cb, arg);
}

bool timer_cancel(timer_t *t) {
    ASSERT(t->magic == TIMER_MAGIC);
    bool was_pending = false;

    spin_lock_saved_state_t state = arch_interrupt_save();
    spin_lock(&timer_lock);
    if (list_in_list(&t->node)) {
        list_delete(&t->node);
        was_pending = true;
    }
    t->cancelled = true;
    t->period = 0;
    int running = t->running_cpu;
    spin_unlock(&timer_lock);

#if WITH_SMP
    /* wait for a callback in flight on another cpu to finish */
    if (running >= 0 && running != (int)arch_curr_cpu_num()) {
        while (t->running_cpu >= 0)
            arch_spinloop_pause();
    }
#else
    (void)running;
#endif
    arch_interrupt_restore(state);
    return was_pending;
}

tk_time_t timer_queue_next_deadline(void) {
    /* callers have interrupts disabled */
    spin_lock(&timer_lock);
    timer_t *t = list_peek_head_type(&timer_queue, timer_t, node);
    tk_time_t d = t ? t->deadline : INFINITE_TIME;
    spin_unlock(&timer_lock);
    return d;
}

void timer_queue_run(tk_time_t now) {
    int cpu = (int)arch_curr_cpu_num();

    spin_lock(&timer_lock);
    for (;;) {
        timer_t *t = list_peek_head_type(&timer_queue, timer_t, node);
        if (!t || t->deadline > now)
            break;
        list_delete(&t->node);
        t->running_cpu = cpu;
        timer_callback cb = t->callback;
        void *arg = t->arg;
        spin_unlock(&timer_lock);

        cb(t, now, arg);

        spin_lock(&timer_lock);
        /* re-queue a periodic timer unless the callback cancelled or re-set it */
        if (t->period && !t->cancelled && !list_in_list(&t->node)) {
            t->deadline += t->period;
            if (t->deadline <= now) /* we fell behind: skip missed periods */
                t->deadline = now + t->period - ((now - t->deadline) % t->period);
            insert_timer(t);
        }
        t->running_cpu = -1;
    }
    spin_unlock(&timer_lock);
}

/* platform timer interrupt */
void tk_timer_tick(void) {
    tk_time_t now = current_time();
    sched_stats.timer_ticks++;
    timer_queue_run(now);
    sched_timer_tick(now);
}
