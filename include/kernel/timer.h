/* TinyKernel - kernel timers (callbacks run in interrupt context) */
#pragma once

#include <tk/list.h>
#include <tk/types.h>

struct timer;
typedef void (*timer_callback)(struct timer *t, tk_time_t now, void *arg);

#define TIMER_MAGIC 0x74696D72 /* 'timr' */

typedef struct timer {
    uint32_t magic;
    struct list_node node;
    tk_time_t deadline;
    tk_time_t period;        /* 0 = one shot */
    timer_callback callback;
    void *arg;
    volatile int running_cpu; /* cpu currently executing the callback, or -1 */
    volatile bool cancelled;
} timer_t;

#define TIMER_INITIAL_VALUE(t) { .magic = TIMER_MAGIC, .node = LIST_INITIAL_CLEARED_VALUE, .running_cpu = -1 }

void timer_initialize(timer_t *t);
void timer_set_oneshot(timer_t *t, tk_time_t delay, timer_callback cb, void *arg);
void timer_set_periodic(timer_t *t, tk_time_t period, timer_callback cb, void *arg);
/*
 * Cancel a timer.  Returns true if it was pending.  On return the callback
 * is guaranteed not to be running on any other cpu, so the timer's storage
 * may be released (unless called from the callback itself).
 */
bool timer_cancel(timer_t *t);

/* ---- internals ---- */
void timer_init(void);
/* called by the platform timer interrupt */
void tk_timer_tick(void);
/* earliest pending kernel timer deadline, INFINITE_TIME if none */
tk_time_t timer_queue_next_deadline(void);
/* run expired timers; called from tk_timer_tick */
void timer_queue_run(tk_time_t now);
/* scheduler side of the tick */
void sched_timer_tick(tk_time_t now);
/* reprogram this cpu's hardware timer for the earliest deadline */
void sched_timer_rearm(void);
