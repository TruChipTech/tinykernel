/* TinyKernel - condition variables */
#include <kernel/condvar.h>
#include <tk/debug.h>
#include <tk/err.h>

void mutex_release_internal(mutex_t *m);

void cond_init(condvar_t *cv) {
    cv->magic = CONDVAR_MAGIC;
    wait_queue_init(&cv->wait);
}

void cond_destroy(condvar_t *cv) {
    ASSERT(cv->magic == CONDVAR_MAGIC);
    wait_queue_destroy(&cv->wait);
    cv->magic = 0;
}

status_t cond_wait_timeout(condvar_t *cv, mutex_t *m, tk_time_t timeout) {
    ASSERT(cv->magic == CONDVAR_MAGIC);
    ASSERT(is_mutex_held(m));

    THREAD_LOCK(state);
    /* release + block is atomic with respect to cond_signal */
    mutex_release_internal(m);
    status_t ret = wait_queue_block(&cv->wait, timeout);
    THREAD_UNLOCK(state);

    mutex_acquire(m);
    return ret;
}

void cond_signal(condvar_t *cv) {
    ASSERT(cv->magic == CONDVAR_MAGIC);
    THREAD_LOCK(state);
    wait_queue_wake_one(&cv->wait, NO_ERROR);
    THREAD_UNLOCK(state);
}

void cond_broadcast(condvar_t *cv) {
    ASSERT(cv->magic == CONDVAR_MAGIC);
    THREAD_LOCK(state);
    wait_queue_wake_all(&cv->wait, NO_ERROR);
    THREAD_UNLOCK(state);
}
