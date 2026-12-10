/* TinyKernel - events */
#include <kernel/event.h>
#include <tk/debug.h>
#include <tk/err.h>

void event_init(event_t *e, bool initial, unsigned int flags) {
    e->magic = EVENT_MAGIC;
    e->signaled = initial;
    e->flags = flags;
    wait_queue_init(&e->wait);
}

void event_destroy(event_t *e) {
    ASSERT(e->magic == EVENT_MAGIC);
    wait_queue_destroy(&e->wait);
    e->magic = 0;
    e->signaled = false;
}

status_t event_wait_timeout(event_t *e, tk_time_t timeout) {
    status_t ret = NO_ERROR;
    ASSERT(e->magic == EVENT_MAGIC);
    THREAD_LOCK(state);
    if (e->signaled) {
        if (e->flags & EVENT_FLAG_AUTOUNSIGNAL)
            e->signaled = false;
    } else {
        ret = wait_queue_block(&e->wait, timeout);
    }
    THREAD_UNLOCK(state);
    return ret;
}

status_t event_signal(event_t *e) {
    ASSERT(e->magic == EVENT_MAGIC);
    THREAD_LOCK(state);
    if (!e->signaled) {
        if (e->flags & EVENT_FLAG_AUTOUNSIGNAL) {
            /* wake exactly one thread; stay signaled only if nobody waits */
            if (wait_queue_wake_one(&e->wait, NO_ERROR) == 0)
                e->signaled = true;
        } else {
            e->signaled = true;
            wait_queue_wake_all(&e->wait, NO_ERROR);
        }
    }
    THREAD_UNLOCK(state);
    return NO_ERROR;
}

status_t event_unsignal(event_t *e) {
    ASSERT(e->magic == EVENT_MAGIC);
    e->signaled = false;
    return NO_ERROR;
}
