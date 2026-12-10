/* TinyKernel - multiprocessor tests (trivially pass on one cpu) */
#include <lib/unittest.h>
#include <kernel/thread.h>
#include <kernel/mp.h>
#include <kernel/spinlock.h>
#include <tk/err.h>

static int report_cpu(void *arg) {
    /* a pinned thread must only ever observe its own cpu */
    int want = (int)(intptr_t)arg;
    for (int i = 0; i < 50; i++) {
        if ((int)arch_curr_cpu_num() != want)
            return -1;
        thread_yield();
    }
    return want;
}

TEST(smp, pinning) {
    EXPECT_GE(mp_num_online(), 1);
    EXPECT_LE(mp_num_online(), SMP_MAX_CPUS);
    for (uint cpu = 0; cpu < SMP_MAX_CPUS; cpu++) {
        if (!mp_is_cpu_online(cpu))
            continue;
        thread_t *t = thread_create("pinned", report_cpu, (void *)(intptr_t)cpu, DEFAULT_PRIORITY, 0);
        ASSERT_TRUE(t != NULL);
        thread_set_pinned_cpu(t, (int)cpu);
        thread_resume(t);
        int ret = -2;
        EXPECT_EQ(thread_join(t, &ret, TK_SEC(5)), NO_ERROR);
        EXPECT_EQ(ret, (int)cpu);
    }
}

static spin_lock_t counter_lock = SPIN_LOCK_INITIAL_VALUE;
static volatile unsigned long locked_counter;

static int spin_worker(void *arg) {
    for (int i = 0; i < 20000; i++) {
        spin_lock_saved_state_t state;
        spin_lock_irqsave(&counter_lock, state);
        locked_counter = locked_counter + 1;
        spin_unlock_irqrestore(&counter_lock, state);
    }
    return 0;
}

TEST(smp, spinlock_contention) {
    thread_t *t[4];
    locked_counter = 0;
    for (int i = 0; i < 4; i++) {
        t[i] = thread_create("spin worker", spin_worker, NULL, DEFAULT_PRIORITY, 0);
        ASSERT_TRUE(t[i] != NULL);
        thread_resume(t[i]);
    }
    for (int i = 0; i < 4; i++)
        EXPECT_EQ(thread_join(t[i], NULL, TK_SEC(20)), NO_ERROR);
    EXPECT_EQ(locked_counter, 4 * 20000UL);
}

#if WITH_SMP
static volatile uint32_t cpus_seen;
static volatile bool smp_stop;

static int cpu_spinner(void *arg) {
    while (!smp_stop)
        __atomic_or_fetch(&cpus_seen, 1u << arch_curr_cpu_num(), __ATOMIC_RELAXED);
    return 0;
}

/* unpinned busy threads must spread over every online cpu */
TEST(smp, load_spreads) {
    thread_t *t[SMP_MAX_CPUS];
    uint n = mp_num_online();
    cpus_seen = 0;
    smp_stop = false;
    for (uint i = 0; i < n; i++) {
        t[i] = thread_create("cpu spinner", cpu_spinner, NULL, LOW_PRIORITY, 0);
        ASSERT_TRUE(t[i] != NULL);
        thread_resume(t[i]);
    }
    for (int k = 0; k < 500 && cpus_seen != mp_online_mask; k++)
        thread_sleep_ms(2);
    smp_stop = true;
    for (uint i = 0; i < n; i++)
        EXPECT_EQ(thread_join(t[i], NULL, TK_SEC(5)), NO_ERROR);
    EXPECT_EQ(cpus_seen, mp_online_mask);
}
#endif
