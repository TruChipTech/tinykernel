/*
 * TinyKernel - smoke test for very small targets
 *
 * The full unit test suite needs a few tens of kilobytes of RAM.  Boards
 * with less (set TEST_MODULES := app/smoketest in the project) run this
 * instead: it checks threads, preemption, sleeping, timers, mutexes,
 * semaphores and the heap using only a few hundred bytes of static memory.
 */
#include <tk/app.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <kernel/thread.h>
#include <kernel/mutex.h>
#include <kernel/semaphore.h>
#include <kernel/timer.h>
#include <lib/heap.h>
#include <platform.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if RUN_TESTS_AT_BOOT

#ifndef SMOKETEST_STACK_SIZE
#define SMOKETEST_STACK_SIZE DEFAULT_STACK_SIZE
#endif

static int failures;
#define CHECK(x) \
    do { if (!(x)) { failures++; printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)

static thread_t helper_thread;
static uint8_t helper_stack[SMOKETEST_STACK_SIZE] __ALIGNED(16);
static mutex_t mutex = MUTEX_INITIAL_VALUE(mutex);
static semaphore_t sem = SEMAPHORE_INITIAL_VALUE(sem, 0);
static volatile int shared;
static volatile bool stop;
static volatile unsigned long spins;

static int helper(void *arg) {
    for (int i = 0; i < 100; i++) {
        mutex_acquire(&mutex);
        int v = shared;
        if ((i & 15) == 0)
            thread_yield();
        shared = v + 1;
        mutex_release(&mutex);
    }
    sem_post(&sem);
    /* now hog the cpu: the main thread must still get to run */
    while (!stop)
        spins++;
    return 42;
}

static void timer_cb(timer_t *t, tk_time_t now, void *arg) {
    sem_post(&sem);
}

static void smoketest_entry(const struct app_descriptor *app, void *args) {
    printf("smoke test starting\n");

    /* threads + mutex */
    thread_t *t = thread_create_etc(&helper_thread, "helper", helper, NULL, DEFAULT_PRIORITY,
                                    helper_stack, sizeof(helper_stack));
    CHECK(t == &helper_thread);
    thread_resume(t);
    for (int i = 0; i < 100; i++) {
        mutex_acquire(&mutex);
        int v = shared;
        if ((i & 7) == 0)
            thread_yield();
        shared = v + 1;
        mutex_release(&mutex);
    }
    CHECK(sem_timedwait(&sem, TK_SEC(5)) == NO_ERROR);
    CHECK(shared == 200);

    /* sleep + time + preemption of the spinning helper */
    tk_time_t start = current_time();
    thread_sleep_ms(30);
    tk_time_t elapsed = current_time() - start;
    CHECK(elapsed >= TK_MSEC(30));
    CHECK(elapsed < TK_MSEC(530));
    CHECK(spins > 0);

    /* timers and waking from interrupt context */
    timer_t timer;
    timer_initialize(&timer);
    start = current_time();
    timer_set_oneshot(&timer, TK_MSEC(10), timer_cb, NULL);
    CHECK(sem_timedwait(&sem, TK_SEC(5)) == NO_ERROR);
    CHECK(current_time() - start >= TK_MSEC(10));
    CHECK(sem_timedwait(&sem, TK_MSEC(5)) == ERR_TIMED_OUT);

    stop = true;
    int ret = 0;
    CHECK(thread_join(t, &ret, TK_SEC(5)) == NO_ERROR);
    CHECK(ret == 42);

    /* heap */
    void *a = malloc(24), *b = malloc(40);
    CHECK(a && b && a != b);
    if (a && b) {
        memset(a, 0x11, 24);
        memset(b, 0x22, 40);
        CHECK(*(unsigned char *)a == 0x11);
    }
    free(a);
    free(b);
    CHECK(heap_validate());

    /* formatted output */
    char buf[24];
    snprintf(buf, sizeof(buf), "%d %s %#x", -7, "ok", 255);
    CHECK(!strcmp(buf, "-7 ok 0xff"));

    dump_all_threads();
    printf("\nTK-TESTS: %s\n", failures ? "FAIL" : "PASS");
    platform_halt(HALT_ACTION_SHUTDOWN, failures ? HALT_REASON_TEST_FAIL : HALT_REASON_TEST_PASS);
}

APP_START(smoketest)
    .entry = smoketest_entry,
    .stack_size = SMOKETEST_STACK_SIZE,
APP_END

#endif
