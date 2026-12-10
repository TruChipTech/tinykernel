/*
 * TinyKernel - self test application
 *
 * In "-test" builds (RUN_TESTS_AT_BOOT) every registered unit test runs at
 * boot, a machine readable verdict line is printed and the machine powers
 * off, which makes QEMU exit.  scripts/run-tests.py looks for the verdict.
 * In normal builds the tests are available through the 'test' command.
 */
#include <tk/app.h>
#include <tk/debug.h>
#include <kernel/thread.h>
#include <lib/heap.h>
#include <lib/unittest.h>
#include <platform.h>
#include <stdio.h>

#if RUN_TESTS_AT_BOOT
static void tests_entry(const struct app_descriptor *app, void *args) {
    int failed = unittest_run(NULL);

    if (!heap_validate()) {
        printf("heap corrupted after tests\n");
        failed++;
    }
    dump_all_threads();
    printf("\nTK-TESTS: %s\n", failed ? "FAIL" : "PASS");
    platform_halt(HALT_ACTION_SHUTDOWN, failed ? HALT_REASON_TEST_FAIL : HALT_REASON_TEST_PASS);
}

#ifndef TESTS_STACK_SIZE
#define TESTS_STACK_SIZE (DEFAULT_STACK_SIZE < 4096 ? 4096 : DEFAULT_STACK_SIZE)
#endif

APP_START(tests)
    .entry = tests_entry,
    .stack_size = TESTS_STACK_SIZE,
APP_END
#endif
