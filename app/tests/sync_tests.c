/* TinyKernel - mutex, semaphore, event, condvar and message queue tests */
#include <lib/unittest.h>
#include <kernel/thread.h>
#include <kernel/mutex.h>
#include <kernel/semaphore.h>
#include <kernel/event.h>
#include <kernel/condvar.h>
#include <kernel/msgqueue.h>
#include <tk/err.h>

/* wait until 't' is blocked (it may be running on another cpu) */
static bool wait_blocked(thread_t *t) {
    for (int i = 0; i < 2000; i++) {
        if (t->state == THREAD_BLOCKED)
            return true;
        thread_sleep_ms(1);
    }
    return false;
}

/* ---- mutex: mutual exclusion ---- */
static mutex_t count_mutex;
static volatile int shared_count;
static volatile int in_critical;
static volatile int violations;

static int mutex_worker(void *arg) {
    for (int i = 0; i < 300; i++) {
        mutex_acquire(&count_mutex);
        if (++in_critical != 1)
            violations++;
        int v = shared_count;
        if ((i & 31) == 0)
            thread_yield(); /* try hard to break exclusion */
        shared_count = v + 1;
        in_critical--;
        mutex_release(&count_mutex);
    }
    return 0;
}

TEST(mutex, exclusion) {
    thread_t *t[4];
    mutex_init(&count_mutex);
    shared_count = in_critical = violations = 0;
    for (int i = 0; i < 4; i++) {
        t[i] = thread_create("mutex worker", mutex_worker, NULL, DEFAULT_PRIORITY - (i & 1), 0);
        ASSERT_TRUE(t[i] != NULL);
        thread_resume(t[i]);
    }
    for (int i = 0; i < 4; i++)
        EXPECT_EQ(thread_join(t[i], NULL, TK_SEC(20)), NO_ERROR);
    EXPECT_EQ(shared_count, 4 * 300);
    EXPECT_EQ(violations, 0);
    mutex_destroy(&count_mutex);
}

/* ---- mutex: timeout + priority inheritance ---- */
static mutex_t pi_mutex;
static semaphore_t pi_locked, pi_release;
static volatile int pi_got;

static int pi_low(void *arg) {
    mutex_acquire(&pi_mutex);
    sem_post(&pi_locked);
    sem_wait(&pi_release);
    mutex_release(&pi_mutex);
    return 0;
}

static int pi_high(void *arg) {
    tk_time_t timeout = (tk_time_t)(uintptr_t)arg ? TK_MSEC((uintptr_t)arg) : INFINITE_TIME;
    status_t err = mutex_acquire_timeout(&pi_mutex, timeout);
    if (err == NO_ERROR) {
        pi_got = 1;
        mutex_release(&pi_mutex);
    }
    return err;
}

TEST(mutex, priority_inheritance) {
    mutex_init(&pi_mutex);
    sem_init(&pi_locked, 0);
    sem_init(&pi_release, 0);
    pi_got = 0;

    thread_t *low = thread_create("pi low", pi_low, NULL, LOW_PRIORITY, 0);
    ASSERT_TRUE(low != NULL);
    thread_resume(low);
    ASSERT_EQ(sem_timedwait(&pi_locked, TK_SEC(5)), NO_ERROR);
    EXPECT_EQ(low->priority, LOW_PRIORITY);
    EXPECT_EQ(mutex_trylock(&pi_mutex), ERR_TIMED_OUT);

    /* a waiter with a timeout boosts the holder only while it waits */
    thread_t *timed = thread_create("pi timed", pi_high, (void *)30, HIGH_PRIORITY + 1, 0);
    ASSERT_TRUE(timed != NULL);
    thread_resume(timed);
    EXPECT_TRUE(wait_blocked(timed));
    EXPECT_EQ(low->priority, HIGH_PRIORITY + 1);
    int ret = 0;
    EXPECT_EQ(thread_join(timed, &ret, TK_SEC(5)), NO_ERROR);
    EXPECT_EQ(ret, ERR_TIMED_OUT);
    EXPECT_EQ(low->priority, LOW_PRIORITY);

    /* a blocked high priority thread lends its priority to the holder */
    thread_t *high = thread_create("pi high", pi_high, NULL, HIGH_PRIORITY, 0);
    ASSERT_TRUE(high != NULL);
    thread_resume(high);
    EXPECT_TRUE(wait_blocked(high));
    EXPECT_EQ(low->priority, HIGH_PRIORITY);
    EXPECT_EQ(low->base_priority, LOW_PRIORITY);
    EXPECT_EQ(pi_got, 0);

    /* let the holder go: the mutex is handed to the waiter, the boost ends */
    sem_post(&pi_release);
    EXPECT_EQ(thread_join(high, &ret, TK_SEC(5)), NO_ERROR);
    EXPECT_EQ(ret, NO_ERROR);
    EXPECT_EQ(pi_got, 1);
    EXPECT_EQ(thread_join(low, NULL, TK_SEC(5)), NO_ERROR);
    EXPECT_TRUE(pi_mutex.holder == NULL);

    mutex_destroy(&pi_mutex);
    sem_destroy(&pi_locked);
    sem_destroy(&pi_release);
}

/* ---- semaphore ---- */
static semaphore_t items;
static volatile int consumed;

static int consumer(void *arg) {
    for (int i = 0; i < 50; i++) {
        if (sem_timedwait(&items, TK_SEC(5)) != NO_ERROR)
            return -1;
        __atomic_add_fetch(&consumed, 1, __ATOMIC_RELAXED);
    }
    return 0;
}

TEST(semaphore, basic) {
    semaphore_t s;
    sem_init(&s, 2);
    EXPECT_EQ(sem_trywait(&s), NO_ERROR);
    EXPECT_EQ(sem_trywait(&s), NO_ERROR);
    EXPECT_EQ(sem_trywait(&s), ERR_TIMED_OUT);
    tk_time_t start = current_time();
    EXPECT_EQ(sem_timedwait(&s, TK_MSEC(20)), ERR_TIMED_OUT);
    EXPECT_GE(current_time() - start, TK_MSEC(20));
    EXPECT_EQ(sem_post(&s), 0);
    EXPECT_EQ(sem_wait(&s), NO_ERROR);
    sem_destroy(&s);
}

TEST(semaphore, producer_consumer) {
    thread_t *c[2];
    sem_init(&items, 0);
    consumed = 0;
    for (int i = 0; i < 2; i++) {
        c[i] = thread_create("consumer", consumer, NULL, DEFAULT_PRIORITY, 0);
        ASSERT_TRUE(c[i] != NULL);
        thread_resume(c[i]);
    }
    for (int i = 0; i < 100; i++) {
        sem_post(&items);
        if ((i % 10) == 0)
            thread_yield();
    }
    for (int i = 0; i < 2; i++) {
        int ret = -1;
        EXPECT_EQ(thread_join(c[i], &ret, TK_SEC(10)), NO_ERROR);
        EXPECT_EQ(ret, 0);
    }
    EXPECT_EQ(consumed, 100);
    EXPECT_EQ(items.count, 0);
    sem_destroy(&items);
}

/* ---- events ---- */
static event_t ev;
static volatile int ev_woken;

static int event_waiter(void *arg) {
    status_t err = event_wait_timeout(&ev, TK_SEC(5));
    if (err == NO_ERROR)
        __atomic_add_fetch(&ev_woken, 1, __ATOMIC_RELAXED);
    return err;
}

TEST(event, manual_wakes_all) {
    thread_t *t[3];
    event_init(&ev, false, 0);
    ev_woken = 0;
    for (int i = 0; i < 3; i++) {
        t[i] = thread_create("ev waiter", event_waiter, NULL, DEFAULT_PRIORITY, 0);
        ASSERT_TRUE(t[i] != NULL);
        thread_resume(t[i]);
    }
    for (int i = 0; i < 3; i++)
        EXPECT_TRUE(wait_blocked(t[i]));
    EXPECT_EQ(ev_woken, 0);
    event_signal(&ev);
    for (int i = 0; i < 3; i++)
        EXPECT_EQ(thread_join(t[i], NULL, TK_SEC(5)), NO_ERROR);
    EXPECT_EQ(ev_woken, 3);
    /* stays signaled until unsignaled */
    EXPECT_EQ(event_wait_timeout(&ev, 0), NO_ERROR);
    event_unsignal(&ev);
    EXPECT_EQ(event_wait_timeout(&ev, TK_MSEC(5)), ERR_TIMED_OUT);
    event_destroy(&ev);
}

TEST(event, autounsignal_wakes_one) {
    thread_t *t[3];
    event_init(&ev, false, EVENT_FLAG_AUTOUNSIGNAL);
    ev_woken = 0;
    for (int i = 0; i < 3; i++) {
        t[i] = thread_create("ev waiter", event_waiter, NULL, DEFAULT_PRIORITY, 0);
        ASSERT_TRUE(t[i] != NULL);
        thread_resume(t[i]);
    }
    for (int i = 0; i < 3; i++)
        EXPECT_TRUE(wait_blocked(t[i]));
    for (int i = 1; i <= 3; i++) {
        event_signal(&ev);
        for (int k = 0; k < 2000 && ev_woken != i; k++)
            thread_sleep_ms(1);
        EXPECT_EQ(ev_woken, i);
    }
    for (int i = 0; i < 3; i++)
        EXPECT_EQ(thread_join(t[i], NULL, TK_SEC(5)), NO_ERROR);
    /* a signal with no waiter is remembered exactly once */
    event_signal(&ev);
    EXPECT_EQ(event_wait_timeout(&ev, 0), NO_ERROR);
    EXPECT_EQ(event_wait_timeout(&ev, 0), ERR_TIMED_OUT);
    event_destroy(&ev);
}

static int destroy_waiter(void *arg) {
    return event_wait(&ev);
}

TEST(event, destroy_wakes_waiters) {
    event_init(&ev, false, 0);
    thread_t *t = thread_create("ev waiter", destroy_waiter, NULL, DEFAULT_PRIORITY, 0);
    ASSERT_TRUE(t != NULL);
    thread_resume(t);
    EXPECT_TRUE(wait_blocked(t));
    event_destroy(&ev);
    int ret = 0;
    EXPECT_EQ(thread_join(t, &ret, TK_SEC(5)), NO_ERROR);
    EXPECT_EQ(ret, ERR_OBJECT_DESTROYED);
}

/* ---- condition variable: bounded buffer ---- */
static mutex_t cv_mutex;
static condvar_t cv_not_empty, cv_not_full;
static int cv_buf[4];
static int cv_count;
static volatile long cv_sum;

static int cv_producer(void *arg) {
    for (int i = 1; i <= 100; i++) {
        mutex_acquire(&cv_mutex);
        while (cv_count == 4)
            cond_wait(&cv_not_full, &cv_mutex);
        cv_buf[cv_count++] = i;
        cond_signal(&cv_not_empty);
        mutex_release(&cv_mutex);
    }
    return 0;
}

static int cv_consumer(void *arg) {
    for (int i = 0; i < 100; i++) {
        mutex_acquire(&cv_mutex);
        while (cv_count == 0)
            cond_wait(&cv_not_empty, &cv_mutex);
        cv_sum += cv_buf[--cv_count];
        cond_signal(&cv_not_full);
        mutex_release(&cv_mutex);
    }
    return 0;
}

TEST(condvar, bounded_buffer) {
    mutex_init(&cv_mutex);
    cond_init(&cv_not_empty);
    cond_init(&cv_not_full);
    cv_count = 0;
    cv_sum = 0;

    /* timeout path: nobody signals */
    mutex_acquire(&cv_mutex);
    EXPECT_EQ(cond_wait_timeout(&cv_not_empty, &cv_mutex, TK_MSEC(10)), ERR_TIMED_OUT);
    EXPECT_TRUE(is_mutex_held(&cv_mutex));
    mutex_release(&cv_mutex);

    thread_t *p = thread_create("cv producer", cv_producer, NULL, DEFAULT_PRIORITY, 0);
    thread_t *c = thread_create("cv consumer", cv_consumer, NULL, DEFAULT_PRIORITY, 0);
    ASSERT_TRUE(p && c);
    thread_resume(c);
    thread_resume(p);
    EXPECT_EQ(thread_join(p, NULL, TK_SEC(10)), NO_ERROR);
    EXPECT_EQ(thread_join(c, NULL, TK_SEC(10)), NO_ERROR);
    EXPECT_EQ(cv_sum, 5050);
    EXPECT_EQ(cv_count, 0);

    cond_destroy(&cv_not_empty);
    cond_destroy(&cv_not_full);
    mutex_destroy(&cv_mutex);
}

/* ---- message queue ---- */
static msgqueue_t mq;

struct msg {
    int seq;
    int payload;
};

static int mq_sender(void *arg) {
    for (int i = 0; i < 64; i++) {
        struct msg m = { i, i * 3 };
        status_t err = msgq_send(&mq, &m, TK_SEC(5));
        if (err < 0)
            return err;
    }
    return 0;
}

TEST(msgqueue, basic) {
    struct msg m = { 0, 0 };
    static struct msg storage[4];

    ASSERT_EQ(msgq_init(&mq, sizeof(struct msg), 4, storage), NO_ERROR);
    EXPECT_EQ(msgq_recv(&mq, &m, 0), ERR_TIMED_OUT);
    EXPECT_EQ(msgq_recv(&mq, &m, TK_MSEC(5)), ERR_TIMED_OUT);
    for (int i = 0; i < 4; i++) {
        m.seq = i;
        EXPECT_EQ(msgq_send(&mq, &m, 0), NO_ERROR);
    }
    EXPECT_EQ(msgq_count(&mq), 4);
    EXPECT_EQ(msgq_send(&mq, &m, 0), ERR_TIMED_OUT);
    EXPECT_EQ(msgq_send(&mq, &m, TK_MSEC(5)), ERR_TIMED_OUT);
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(msgq_recv(&mq, &m, 0), NO_ERROR);
        EXPECT_EQ(m.seq, i);
    }

    /* a sender that keeps hitting the full queue */
    thread_t *t = thread_create("mq sender", mq_sender, NULL, DEFAULT_PRIORITY, 0);
    ASSERT_TRUE(t != NULL);
    thread_resume(t);
    for (int i = 0; i < 64; i++) {
        ASSERT_EQ(msgq_recv(&mq, &m, TK_SEC(5)), NO_ERROR);
        EXPECT_EQ(m.seq, i);
        EXPECT_EQ(m.payload, i * 3);
    }
    int ret = -1;
    EXPECT_EQ(thread_join(t, &ret, TK_SEC(5)), NO_ERROR);
    EXPECT_EQ(ret, 0);
    msgq_destroy(&mq);
}
