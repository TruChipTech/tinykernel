/* TinyKernel - timer tests */
#include <lib/unittest.h>
#include <kernel/thread.h>
#include <kernel/timer.h>
#include <kernel/event.h>
#include <kernel/semaphore.h>
#include <tk/err.h>

static event_t timer_event;
static volatile tk_time_t fired_at;
static volatile int fire_count;

static void oneshot_cb(timer_t *t, tk_time_t now, void *arg) {
    fired_at = now;
    fire_count++;
    event_signal(&timer_event); /* waking a thread from interrupt context */
}

TEST(timer, oneshot) {
    timer_t t;
    timer_initialize(&t);
    event_init(&timer_event, false, EVENT_FLAG_AUTOUNSIGNAL);
    fire_count = 0;

    tk_time_t start = current_time();
    timer_set_oneshot(&t, TK_MSEC(20), oneshot_cb, NULL);
    EXPECT_EQ(event_wait_timeout(&timer_event, TK_SEC(5)), NO_ERROR);
    EXPECT_GE(fired_at - start, TK_MSEC(20));
    EXPECT_LT(fired_at - start, TK_MSEC(20) + TK_MSEC(500));
    thread_sleep_ms(30);
    EXPECT_EQ(fire_count, 1);
    EXPECT_FALSE(timer_cancel(&t));
    event_destroy(&timer_event);
}

static void count_cb(timer_t *t, tk_time_t now, void *arg) {
    (*(volatile int *)arg)++;
}

TEST(timer, periodic) {
    timer_t t;
    volatile int count = 0;
    timer_initialize(&t);
    timer_set_periodic(&t, TK_MSEC(10), count_cb, (void *)&count);
    thread_sleep_ms(105);
    timer_cancel(&t);
    int n = count;
    EXPECT_GE(n, 5);
    EXPECT_LE(n, 11);
    thread_sleep_ms(30);
    EXPECT_EQ(count, n); /* really stopped */
}

TEST(timer, cancel) {
    timer_t t;
    volatile int count = 0;
    timer_initialize(&t);
    timer_set_oneshot(&t, TK_MSEC(40), count_cb, (void *)&count);
    EXPECT_TRUE(timer_cancel(&t));
    thread_sleep_ms(60);
    EXPECT_EQ(count, 0);
    /* re-arming replaces the previous deadline */
    timer_set_oneshot(&t, TK_SEC(100), count_cb, (void *)&count);
    timer_set_oneshot(&t, TK_MSEC(5), count_cb, (void *)&count);
    thread_sleep_ms(30);
    EXPECT_EQ(count, 1);
    EXPECT_FALSE(timer_cancel(&t));
}

/* many timers, set out of order, must fire in deadline order */
static volatile int seq_next;
static volatile int seq_errors;
static semaphore_t seq_done;

static void seq_cb(timer_t *t, tk_time_t now, void *arg) {
    if ((int)(intptr_t)arg != seq_next)
        seq_errors++;
    seq_next++;
    sem_post(&seq_done);
}

TEST(timer, ordering) {
    enum { N = 8 };
    static timer_t timers[N];
    static const int delay_order[N] = { 5, 2, 7, 0, 3, 6, 1, 4 };

    sem_init(&seq_done, 0);
    seq_next = seq_errors = 0;
    for (int i = 0; i < N; i++) {
        int rank = delay_order[i];
        timer_initialize(&timers[i]);
        timer_set_oneshot(&timers[i], TK_MSEC(10 + rank * 5), seq_cb, (void *)(intptr_t)rank);
    }
    for (int i = 0; i < N; i++)
        EXPECT_EQ(sem_timedwait(&seq_done, TK_SEC(5)), NO_ERROR);
    EXPECT_EQ(seq_errors, 0);
    EXPECT_EQ(seq_next, N);
    sem_destroy(&seq_done);
}

/* a timer that re-arms itself from its own callback */
static void rearm_cb(timer_t *t, tk_time_t now, void *arg) {
    volatile int *count = arg;
    if (++(*count) < 5)
        timer_set_oneshot(t, TK_MSEC(4), rearm_cb, arg);
}

TEST(timer, rearm_from_callback) {
    timer_t t;
    volatile int count = 0;
    timer_initialize(&t);
    timer_set_oneshot(&t, TK_MSEC(4), rearm_cb, (void *)&count);
    for (int i = 0; i < 2000 && count < 5; i++)
        thread_sleep_ms(1);
    EXPECT_EQ(count, 5);
    thread_sleep_ms(20);
    EXPECT_EQ(count, 5);
    timer_cancel(&t);
}
