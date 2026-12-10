/* TinyKernel - kernel entry point */
#include <arch.h>
#include <platform.h>
#include <tk/app.h>
#include <tk/debug.h>
#include <tk/init.h>
#include <tk/version.h>
#include <kernel/thread.h>
#include <kernel/timer.h>
#include <kernel/mp.h>
#include <lib/heap.h>

void tk_main(void) __NO_RETURN;

/* second stage: runs in the "init" thread with the scheduler live */
static int bootstrap2(void *arg) {
    tk_init_level(TK_INIT_LEVEL_KERNEL + 1, TK_INIT_LEVEL_ARCH - 1);
    arch_init();
    tk_init_level(TK_INIT_LEVEL_ARCH, TK_INIT_LEVEL_PLATFORM - 1);
    platform_init();
    tk_init_level(TK_INIT_LEVEL_PLATFORM, TK_INIT_LEVEL_APPS - 1);
    apps_init();
    tk_init_level(TK_INIT_LEVEL_APPS, TK_INIT_LEVEL_LAST);
    return 0;
}

/*
 * Called by the arch start code on the boot cpu: interrupts disabled,
 * running on the boot stack, .bss cleared and .data in place.
 */
void tk_main(void) {
    thread_init_early();
    arch_early_init();
    platform_early_init();

    dprintf(ALWAYS, "\nwelcome to TinyKernel %s  (%s on %s/%s, %u cpu%s max)\n\n", TK_VERSION_STRING,
            TK_PROJECT, TK_PLATFORM, TK_ARCH, (unsigned)SMP_MAX_CPUS, SMP_MAX_CPUS > 1 ? "s" : "");

    tk_init_level(TK_INIT_LEVEL_EARLIEST, TK_INIT_LEVEL_HEAP - 1);
    heap_init();
    tk_init_level(TK_INIT_LEVEL_HEAP, TK_INIT_LEVEL_KERNEL - 1);
    timer_init();
    tk_init_level(TK_INIT_LEVEL_KERNEL, TK_INIT_LEVEL_KERNEL);

    thread_t *t = thread_create("init", bootstrap2, NULL, DEFAULT_PRIORITY, DEFAULT_STACK_SIZE);
    if (!t)
        panic("could not create the init thread\n");
    thread_detach_and_resume(t);

    /* the boot context turns into this cpu's idle thread */
    thread_become_idle();
}
