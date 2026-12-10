/* TinyKernel - mutex with priority inheritance */
#pragma once

#include <kernel/thread.h>

#define MUTEX_MAGIC 0x6D757478 /* 'mutx' */

typedef struct mutex {
    uint32_t magic;
    thread_t *holder;
    wait_queue_t wait;
    struct list_node held_node;   /* in holder->held_mutexes */
} mutex_t;

#define MUTEX_INITIAL_VALUE(m) { \
    .magic = MUTEX_MAGIC, .holder = NULL, \
    .wait = WAIT_QUEUE_INITIAL_VALUE((m).wait), \
    .held_node = LIST_INITIAL_CLEARED_VALUE }

void mutex_init(mutex_t *m);
void mutex_destroy(mutex_t *m);
status_t mutex_acquire_timeout(mutex_t *m, tk_time_t timeout);
status_t mutex_release(mutex_t *m);

static inline status_t mutex_acquire(mutex_t *m) { return mutex_acquire_timeout(m, INFINITE_TIME); }
static inline status_t mutex_trylock(mutex_t *m) { return mutex_acquire_timeout(m, 0); }
static inline bool is_mutex_held(const mutex_t *m) { return m->holder == get_current_thread(); }
