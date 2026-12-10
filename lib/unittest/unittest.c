/* TinyKernel - unit test runner */
#include <lib/unittest.h>
#include <tk/console_cmd.h>
#include <kernel/thread.h>
#include <stdio.h>
#include <string.h>

extern const struct unittest __start_tk_tests[];
extern const struct unittest __stop_tk_tests[];

static volatile int current_failures;

void unittest_fail(const char *file, int line, const char *expr, long long a, long long b, bool has_values) {
    __atomic_add_fetch(&current_failures, 1, __ATOMIC_RELAXED);
    if (has_values)
        printf("    FAILED %s:%d: %s  (%lld vs %lld)\n", file, line, expr, a, b);
    else
        printf("    FAILED %s:%d: %s\n", file, line, expr);
}

int unittest_run(const char *suite) {
    int run = 0, failed = 0;
    tk_time_t start = current_time();

    for (const struct unittest *t = __start_tk_tests; t != __stop_tk_tests; t++) {
        if (suite && strcmp(suite, t->suite))
            continue;
        printf("[ RUN  ] %s.%s\n", t->suite, t->name);
        current_failures = 0;
        tk_time_t t0 = current_time();
        t->fn();
        unsigned long ms = (unsigned long)((current_time() - t0) / 1000000ULL);
        run++;
        if (current_failures) {
            failed++;
            printf("[ FAIL ] %s.%s (%lu ms)\n", t->suite, t->name, ms);
        } else {
            printf("[  OK  ] %s.%s (%lu ms)\n", t->suite, t->name, ms);
        }
    }
    printf("\n%d test%s run, %d failed, %lu ms\n", run, run == 1 ? "" : "s", failed,
           (unsigned long)((current_time() - start) / 1000000ULL));
    return failed;
}

static int cmd_test(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "list")) {
        for (const struct unittest *t = __start_tk_tests; t != __stop_tk_tests; t++)
            printf("%s.%s\n", t->suite, t->name);
        return 0;
    }
    return unittest_run(argc > 1 ? argv[1] : NULL);
}
STATIC_COMMAND("test", "test [suite|list]: run unit tests", cmd_test)
