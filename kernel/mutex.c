/*
 * TinyKernel - mutex with priority inheritance
 *
 * While a thread waits for a mutex, the holder runs at least at the waiter's
 * priority (transitively through chains of mutexes), which bounds priority
 * inversion.  Ownership is handed directly to the highest priority waiter on
 * release, so a mutex can not be "stolen" by a third thread.
 */
#include <kernel/mutex.h>
#include <tk/debug.h>
#include <tk/err.h>

void mutex_init(mutex_t *m) {
    m->magic = MUTEX_MAGIC;
    m->holder = NULL;
    wait_queue_init(&m->wait);
    list_clear_node(&m->held_node);
}

void mutex_destroy(mutex_t *m) {
    ASSERT(m->magic == MUTEX_MAGIC);
    THREAD_LOCK(state);
    if (unlikely(m->holder && m->holder != get_current_thread()))
        panic("mutex_destroy: thread '%s' tried to destroy a mutex held by '%s'\n",
              get_current_thread()->name, m->holder->name);
    if (m->holder)
        list_delete(&m->held_node);
    m->holder = NULL;
    m->magic = 0;
    wait_queue_wake_all(&m->wait, ERR_OBJECT_DESTROYED);
    m->wait.magic = 0;
    thread_pi_propagate(get_current_thread());
    THREAD_UNLOCK(state);
}

status_t mutex_acquire_timeout(mutex_t *m, tk_time_t timeout) {
    thread_t *cur = get_current_thread();
    status_t ret = NO_ERROR;

    ASSERT(m->magic == MUTEX_MAGIC);
    if (unlikely(m->holder == cur))
        panic("mutex_acquire: thread '%s' tried to acquire mutex %p it already owns\n", cur->name, m);

    THREAD_LOCK(state);
    if (likely(m->holder == NULL)) {
        m->holder = cur;
        list_add_tail(&cur->held_mutexes, &m->held_node);
    } else if (timeout == 0) {
        ret = ERR_TIMED_OUT;
    } else {
        /* lend our priority to the chain of holders */
        thread_t *t = m->holder;
        for (int depth = 0; t && t->priority < cur->priority && depth < 16; depth++) {
            sched_change_priority(t, cur->priority);
            t = t->blocked_mutex ? t->blocked_mutex->holder : NULL;
        }
        cur->blocked_mutex = m;
        ret = wait_queue_block(&m->wait, timeout);
        cur->blocked_mutex = NULL;
        /*
         * On success the releasing thread already made us the holder.
         * On timeout the tick handler has dropped the boost we lent.
         */
        DEBUG_ASSERT(ret != NO_ERROR || m->holder == cur);
    }
    THREAD_UNLOCK(state);
    return ret;
}

/* sched_lock held */
static void mutex_release_locked(mutex_t *m, thread_t *cur) {
    list_delete(&m->held_node);
    thread_t *next = wait_queue_peek(&m->wait);
    if (next) {
        /* hand off ownership */
        m->holder = next;
        list_add_tail(&next->held_mutexes, &m->held_node);
        next->blocked_mutex = NULL;
        wait_queue_wake_one(&m->wait, NO_ERROR);
    } else {
        m->holder = NULL;
    }
    /* drop any priority we inherited through this mutex */
    thread_pi_propagate(cur);
}

status_t mutex_release(mutex_t *m) {
    thread_t *cur = get_current_thread();

    ASSERT(m->magic == MUTEX_MAGIC);
    if (unlikely(m->holder != cur))
        panic("mutex_release: thread '%s' tried to release mutex %p owned by '%s'\n", cur->name, m,
              m->holder ? m->holder->name : "nobody");

    THREAD_LOCK(state);
    mutex_release_locked(m, cur);
    THREAD_UNLOCK(state);
    return NO_ERROR;
}

/* used by condvars: release with the scheduler lock already held */
void mutex_release_internal(mutex_t *m);
void mutex_release_internal(mutex_t *m) {
    mutex_release_locked(m, get_current_thread());
}
