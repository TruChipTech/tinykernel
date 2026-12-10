/* TinyKernel - interactive shell application */
#include <tk/app.h>
#include <tk/console_cmd.h>

static void shell_entry(const struct app_descriptor *app, void *args) {
#if RUN_TESTS_AT_BOOT
    /* the test app owns the console in self-test builds */
    return;
#else
    console_start();
#endif
}

APP_START(shell)
    .entry = shell_entry,
#ifdef SHELL_STACK_SIZE
    .stack_size = SHELL_STACK_SIZE,
#endif
APP_END
