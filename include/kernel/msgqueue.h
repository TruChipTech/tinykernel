/* TinyKernel - bounded queue of fixed size messages */
#pragma once

#include <kernel/thread.h>

#define MSGQ_MAGIC 0x6D736771 /* 'msgq' */

typedef struct msgqueue {
    uint32_t magic;
    uint8_t *buf;
    size_t msg_size;
    size_t capacity;
    size_t head, count;
    bool free_buf;
    wait_queue_t send_wait;
    wait_queue_t recv_wait;
} msgqueue_t;

/* 'storage' may be NULL (allocated from the heap) or capacity*msg_size bytes */
status_t msgq_init(msgqueue_t *q, size_t msg_size, size_t capacity, void *storage);
void msgq_destroy(msgqueue_t *q);
/* with timeout 0 both are safe from interrupt context */
status_t msgq_send(msgqueue_t *q, const void *msg, tk_time_t timeout);
status_t msgq_recv(msgqueue_t *q, void *msg, tk_time_t timeout);
size_t msgq_count(msgqueue_t *q);
