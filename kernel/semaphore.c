/* TinyKernel - counting semaphore */
#include <kernel/semaphore.h>
#include <tk/debug.h>
#include <tk/err.h>

void sem_init(semaphore_t *sem, unsigned int value) {
    sem->magic = SEMAPHORE_MAGIC;
    sem->count = value;
    wait_queue_init(&sem->wait);
}

void sem_destroy(semaphore_t *sem) {
    ASSERT(sem->magic == SEMAPHORE_MAGIC);
    wait_queue_destroy(&sem->wait);
    sem->magic = 0;
}

int sem_post(semaphore_t *sem) {
    ASSERT(sem->magic == SEMAPHORE_MAGIC);
    THREAD_LOCK(state);
    /* hand the token straight to a waiter if there is one */
    int woken = wait_queue_wake_one(&sem->wait, NO_ERROR);
    if (!woken)
        sem->count++;
    THREAD_UNLOCK(state);
    return woken;
}

status_t sem_timedwait(semaphore_t *sem, tk_time_t timeout) {
    status_t ret = NO_ERROR;
    ASSERT(sem->magic == SEMAPHORE_MAGIC);
    THREAD_LOCK(state);
    if (sem->count > 0)
        sem->count--;
    else
        ret = wait_queue_block(&sem->wait, timeout);
    THREAD_UNLOCK(state);
    return ret;
}
