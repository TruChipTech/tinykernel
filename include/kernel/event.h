/* TinyKernel - events (binary signals) */
#pragma once

#include <kernel/thread.h>

#define EVENT_MAGIC 0x65766E74 /* 'evnt' */
#define EVENT_FLAG_AUTOUNSIGNAL 1  /* wake exactly one waiter per signal */

typedef struct event {
    uint32_t magic;
    bool signaled;
    unsigned int flags;
    wait_queue_t wait;
} event_t;

#define EVENT_INITIAL_VALUE(e, initial, _flags) { \
    .magic = EVENT_MAGIC, .signaled = (initial), .flags = (_flags), \
    .wait = WAIT_QUEUE_INITIAL_VALUE((e).wait) }

void event_init(event_t *e, bool initial, unsigned int flags);
void event_destroy(event_t *e);
status_t event_wait_timeout(event_t *e, tk_time_t timeout);
/* safe from interrupt context */
status_t event_signal(event_t *e);
status_t event_unsignal(event_t *e);
static inline status_t event_wait(event_t *e) { return event_wait_timeout(e, INFINITE_TIME); }
