/* TinyKernel - thread and scheduler tests */
#include <lib/unittest.h>
#include <kernel/thread.h>
#include <kernel/event.h>
#include <kernel/semaphore.h>
#include <tk/err.h>
#include <string.h>

static int return_arg(void *arg) {
    return (int)(intptr_t)arg;
}

TEST(thread, create_join) {
    thread_t *t[4];
    for (int i = 0; i < 4; i++) {
        t[i] = thread_create("joiner", return_arg, (void *)(intptr_t)(100 + i), DEFAULT_PRIORITY, 0);
        ASSERT_TRUE(t[i] != NULL);
        EXPECT_EQ(thread_resume(t[i]), NO_ERROR);
    }
    for (int i = 0; i < 4; i++) {
        int ret = -1;
        EXPECT_EQ(thread_join(t[i], &ret, TK_SEC(5)), NO_ERROR);
        EXPECT_EQ(ret, 100 + i);
    }
}

static int sleeper(void *arg) {
    thread_sleep_ms(50);
    return 7;
}

TEST(thread, join_timeout) {
    thread_t *t = thread_create("sleeper", sleeper, NULL, DEFAULT_PRIORITY, 0);
    ASSERT_TRUE(t != NULL);
    thread_resume(t);
    EXPECT_EQ(thread_join(t, NULL, TK_MSEC(5)), ERR_TIMED_OUT);
    int ret = 0;
    EXPECT_EQ(thread_join(t, &ret, TK_SEC(5)), NO_ERROR);
    EXPECT_EQ(ret, 7);
}

static semaphore_t detach_sem;
static int detached_thread(void *arg) {
    sem_post(&detach_sem);
    return 0;
}

TEST(thread, detach) {
    sem_init(&detach_sem, 0);
    for (int i = 0; i < 8; i++) {
        thread_t *t = thread_create("detached", detached_thread, NULL, DEFAULT_PRIORITY, 0);
        ASSERT_TRUE(t != NULL);
        EXPECT_EQ(thread_detach_and_resume(t), NO_ERROR);
        EXPECT_EQ(sem_timedwait(&detach_sem, TK_SEC(5)), NO_ERROR);
    }
    thread_sleep_ms(2);
    thread_reap();
    sem_destroy(&detach_sem);
}

TEST(thread, static_thread) {
    static thread_t tstruct;
    static uint8_t stack[DEFAULT_STACK_SIZE] __ALIGNED(16);
    thread_t *t = thread_create_etc(&tstruct, "static", return_arg, (void *)55, DEFAULT_PRIORITY, stack,
                                    sizeof(stack));
    ASSERT_TRUE(t == &tstruct);
    thread_resume(t);
    int ret = 0;
    EXPECT_EQ(thread_join(t, &ret, TK_SEC(5)), NO_ERROR);
    EXPECT_EQ(ret, 55);
}

TEST(thread, sleep) {
    for (unsigned ms = 1; ms <= 64; ms *= 4) {
        tk_time_t start = current_time();
        thread_sleep_ms(ms);
        tk_time_t elapsed = current_time() - start;
        EXPECT_GE(elapsed, TK_MSEC(ms));
        EXPECT_LT(elapsed, TK_MSEC(ms) + TK_MSEC(500));
    }
    /* time is monotonic */
    tk_time_t last = current_time();
    for (int i = 0; i < 1000; i++) {
        tk_time_t now = current_time();
        EXPECT_GE(now, last);
        last = now;
    }
}

/* ---- priorities: a higher priority thread always runs first ---- */
static volatile int order[4];
static volatile int order_idx;
static spin_lock_t order_lock = SPIN_LOCK_INITIAL_VALUE;
static event_t start_event;

static int order_thread(void *arg) {
    event_wait(&start_event);
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&order_lock, state);
    order[order_idx++] = (int)(intptr_t)arg;
    spin_unlock_irqrestore(&order_lock, state);
    return 0;
}

TEST(thread, priority_order) {
    thread_t *t[4];
    thread_t *self = get_current_thread();
    int saved = self->base_priority;

    /* pin everything to this cpu so the ordering is strict even with SMP */
    int cpu = (int)arch_curr_cpu_num();
    thread_set_pinned_cpu(self, cpu);
    cpu = (int)arch_curr_cpu_num();
    thread_set_priority(self, HIGH_PRIORITY);

    event_init(&start_event, false, 0);
    order_idx = 0;
    for (int i = 0; i < 4; i++) {
        /* created in ascending priority order: 5, 9, 13, 17 */
        t[i] = thread_create("order", order_thread, (void *)(intptr_t)i, 5 + i * 4, 0);
        ASSERT_TRUE(t[i] != NULL);
        thread_set_pinned_cpu(t[i], cpu);
        thread_resume(t[i]);
    }
    thread_sleep_ms(5); /* let them all block on the event */
    event_signal(&start_event);
    for (int i = 0; i < 4; i++)
        EXPECT_EQ(thread_join(t[i], NULL, TK_SEC(5)), NO_ERROR);
    /* must have run highest priority first */
    for (int i = 0; i < 4; i++)
        EXPECT_EQ(order[i], 3 - i);

    event_destroy(&start_event);
    thread_set_priority(self, saved);
    thread_set_pinned_cpu(self, -1);
}

/* ---- preemption: equal priority busy threads share the cpu ---- */
static volatile bool spin_stop;
static volatile unsigned long spin_count[3];

static int spinner(void *arg) {
    int idx = (int)(intptr_t)arg;
    while (!spin_stop)
        spin_count[idx]++;
    return 0;
}

TEST(thread, round_robin) {
    thread_t *t[3];
    int cpu = (int)arch_curr_cpu_num();

    spin_stop = false;
    for (int i = 0; i < 3; i++) {
        spin_count[i] = 0;
        t[i] = thread_create("spinner", spinner, (void *)(intptr_t)i, LOW_PRIORITY, 0);
        ASSERT_TRUE(t[i] != NULL);
        thread_set_pinned_cpu(t[i], cpu);
        thread_resume(t[i]);
    }
    /* we have a higher priority, so the sleep ends on time despite the spinners */
    tk_time_t start = current_time();
    thread_sleep_ms(150);
    EXPECT_LT(current_time() - start, TK_MSEC(150) + TK_MSEC(500));
    spin_stop = true;
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ(thread_join(t[i], NULL, TK_SEC(5)), NO_ERROR);
        /* nobody starved */
        EXPECT_GT(spin_count[i], 0);
    }
}

static volatile int yield_turns;
static int yielder(void *arg) {
    for (int i = 0; i < 100; i++) {
        yield_turns++;
        thread_yield();
    }
    return 0;
}

TEST(thread, yield) {
    thread_t *a = thread_create("yield a", yielder, NULL, DEFAULT_PRIORITY, 0);
    thread_t *b = thread_create("yield b", yielder, NULL, DEFAULT_PRIORITY, 0);
    ASSERT_TRUE(a && b);
    yield_turns = 0;
    thread_resume(a);
    thread_resume(b);
    EXPECT_EQ(thread_join(a, NULL, TK_SEC(5)), NO_ERROR);
    EXPECT_EQ(thread_join(b, NULL, TK_SEC(5)), NO_ERROR);
    EXPECT_GE(yield_turns, 150); /* unsynchronized counter: allow some lost updates on SMP */
}

TEST(thread, tls_and_name) {
    thread_t *self = get_current_thread();
    EXPECT_EQ(self->magic, THREAD_MAGIC);
    EXPECT_EQ(self->state, THREAD_RUNNING);
    uintptr_t old = tls_set(1, 0x1234);
    EXPECT_EQ(tls_get(1), 0x1234);
    tls_set(1, old);
    EXPECT_GT(thread_stack_used(self), 0);
    EXPECT_LT(thread_stack_used(self), self->stack_size);
}
