/* TinyKernel - priority ordered wait queues (the building block of all blocking objects) */
#pragma once

#include <tk/list.h>
#include <tk/types.h>

struct thread;

typedef struct wait_queue {
    uint32_t magic;
    struct list_node list;   /* highest priority first, FIFO among equals */
    int count;
} wait_queue_t;

#define WAIT_QUEUE_MAGIC 0x77616974 /* 'wait' */
#define WAIT_QUEUE_INITIAL_VALUE(q) { .magic = WAIT_QUEUE_MAGIC, .list = LIST_INITIAL_VALUE((q).list), .count = 0 }

void wait_queue_init(wait_queue_t *wait);
/* wakes all waiters with ERR_OBJECT_DESTROYED */
void wait_queue_destroy(wait_queue_t *wait);

/*
 * All of the following must be called with the scheduler lock held
 * (see THREAD_LOCK in kernel/thread.h).
 */
status_t wait_queue_block(wait_queue_t *wait, tk_time_t timeout);
int wait_queue_wake_one(wait_queue_t *wait, status_t wait_queue_error);
int wait_queue_wake_all(wait_queue_t *wait, status_t wait_queue_error);
struct thread *wait_queue_peek(wait_queue_t *wait);
status_t thread_unblock_from_wait_queue(struct thread *t, status_t wait_queue_error);
