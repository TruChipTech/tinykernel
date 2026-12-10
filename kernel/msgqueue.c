/* TinyKernel - bounded message queue */
#include <kernel/msgqueue.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <stdlib.h>
#include <string.h>

status_t msgq_init(msgqueue_t *q, size_t msg_size, size_t capacity, void *storage) {
    if (msg_size == 0 || capacity == 0)
        return ERR_INVALID_ARGS;
    q->free_buf = false;
    if (!storage) {
        storage = malloc(msg_size * capacity);
        if (!storage)
            return ERR_NO_MEMORY;
        q->free_buf = true;
    }
    q->buf = storage;
    q->msg_size = msg_size;
    q->capacity = capacity;
    q->head = q->count = 0;
    wait_queue_init(&q->send_wait);
    wait_queue_init(&q->recv_wait);
    q->magic = MSGQ_MAGIC;
    return NO_ERROR;
}

void msgq_destroy(msgqueue_t *q) {
    ASSERT(q->magic == MSGQ_MAGIC);
    wait_queue_destroy(&q->send_wait);
    wait_queue_destroy(&q->recv_wait);
    q->magic = 0;
    if (q->free_buf)
        free(q->buf);
}

/* remaining part of a timeout that started at 'start' */
static tk_time_t remaining(tk_time_t timeout, tk_time_t start) {
    if (timeout == INFINITE_TIME || timeout == 0)
        return timeout;
    tk_time_t elapsed = current_time() - start;
    return (elapsed >= timeout) ? 0 : timeout - elapsed;
}

status_t msgq_send(msgqueue_t *q, const void *msg, tk_time_t timeout) {
    ASSERT(q->magic == MSGQ_MAGIC);
    tk_time_t start = (timeout && timeout != INFINITE_TIME) ? current_time() : 0;
    status_t ret = NO_ERROR;

    THREAD_LOCK(state);
    while (q->count == q->capacity) {
        ret = wait_queue_block(&q->send_wait, remaining(timeout, start));
        if (ret < 0)
            goto out;
    }
    memcpy(q->buf + ((q->head + q->count) % q->capacity) * q->msg_size, msg, q->msg_size);
    q->count++;
    wait_queue_wake_one(&q->recv_wait, NO_ERROR);
out:
    THREAD_UNLOCK(state);
    return ret;
}

status_t msgq_recv(msgqueue_t *q, void *msg, tk_time_t timeout) {
    ASSERT(q->magic == MSGQ_MAGIC);
    tk_time_t start = (timeout && timeout != INFINITE_TIME) ? current_time() : 0;
    status_t ret = NO_ERROR;

    THREAD_LOCK(state);
    while (q->count == 0) {
        ret = wait_queue_block(&q->recv_wait, remaining(timeout, start));
        if (ret < 0)
            goto out;
    }
    memcpy(msg, q->buf + q->head * q->msg_size, q->msg_size);
    q->head = (q->head + 1) % q->capacity;
    q->count--;
    wait_queue_wake_one(&q->send_wait, NO_ERROR);
out:
    THREAD_UNLOCK(state);
    return ret;
}

size_t msgq_count(msgqueue_t *q) {
    return q->count;
}
