/* TinyKernel - condition variables */
#pragma once

#include <kernel/mutex.h>

#define CONDVAR_MAGIC 0x636F6E64 /* 'cond' */

typedef struct condvar {
    uint32_t magic;
    wait_queue_t wait;
} condvar_t;

#define CONDVAR_INITIAL_VALUE(c) { .magic = CONDVAR_MAGIC, .wait = WAIT_QUEUE_INITIAL_VALUE((c).wait) }

void cond_init(condvar_t *cv);
void cond_destroy(condvar_t *cv);
/* atomically release 'm' and wait; 'm' is re-acquired before returning */
status_t cond_wait_timeout(condvar_t *cv, mutex_t *m, tk_time_t timeout);
static inline status_t cond_wait(condvar_t *cv, mutex_t *m) { return cond_wait_timeout(cv, m, INFINITE_TIME); }
void cond_signal(condvar_t *cv);
void cond_broadcast(condvar_t *cv);
