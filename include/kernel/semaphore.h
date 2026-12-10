/* TinyKernel - counting semaphore */
#pragma once

#include <kernel/thread.h>

#define SEMAPHORE_MAGIC 0x73656D61 /* 'sema' */

typedef struct semaphore {
    uint32_t magic;
    unsigned int count;
    wait_queue_t wait;
} semaphore_t;

#define SEMAPHORE_INITIAL_VALUE(s, _count) { \
    .magic = SEMAPHORE_MAGIC, .count = (_count), .wait = WAIT_QUEUE_INITIAL_VALUE((s).wait) }

void sem_init(semaphore_t *sem, unsigned int value);
void sem_destroy(semaphore_t *sem);
/* safe from interrupt context; returns the number of threads woken (0 or 1) */
int sem_post(semaphore_t *sem);
status_t sem_timedwait(semaphore_t *sem, tk_time_t timeout);
static inline status_t sem_wait(semaphore_t *sem) { return sem_timedwait(sem, INFINITE_TIME); }
static inline status_t sem_trywait(semaphore_t *sem) { return sem_timedwait(sem, 0); }
