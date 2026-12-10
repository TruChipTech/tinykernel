/* TinyKernel - panic, backtrace, hexdump, kernel shell commands */
#include <tk/debug.h>
#include <tk/console_cmd.h>
#include <tk/version.h>
#include <kernel/thread.h>
#include <kernel/mp.h>
#include <platform.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

volatile int tk_panicking;

__WEAK int arch_backtrace(uintptr_t *pcs, int max) {
    return 0;
}

void tk_backtrace(void) {
    uintptr_t pcs[16];
    int n = arch_backtrace(pcs, countof(pcs));
    if (n <= 0)
        return;
    printf("backtrace:");
    for (int i = 0; i < n; i++)
        printf(" %#lx", (unsigned long)pcs[i]);
    printf("\n");
}

void panic(const char *fmt, ...) {
    arch_disable_ints();
    if (tk_panicking) {
        /* panic inside panic: give up quietly */
        platform_halt(HALT_ACTION_HALT, HALT_REASON_SW_PANIC);
    }
    tk_panicking = 1;
    mp_halt_others();

    printf("\n*** PANIC *** (cpu %u, thread '%s'): ", arch_curr_cpu_num(),
           get_current_thread() ? get_current_thread()->name : "?");
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    tk_backtrace();

    platform_halt(HALT_ACTION_HALT, HALT_REASON_SW_PANIC);
}

void hexdump(const void *ptr, size_t len) {
    uintptr_t address = (uintptr_t)ptr;
    for (size_t count = 0; count < len; count += 16) {
        printf("0x%08lx: ", (unsigned long)(address + count));
        size_t s = MIN(len - count, 16);
        for (size_t i = 0; i < 16; i += 4) {
            if (i < ROUNDUP(s, 4)) {
                uint32_t w;
                memcpy(&w, (const void *)(address + count + i), sizeof(w));
                printf("%08x ", (unsigned int)w);
            } else {
                printf("         ");
            }
        }
        printf("|");
        for (size_t i = 0; i < s; i++) {
            char c = *(const char *)(address + count + i);
            printf("%c", isprint((unsigned char)c) ? c : '.');
        }
        printf("|\n");
    }
}

void hexdump8(const void *ptr, size_t len) {
    uintptr_t address = (uintptr_t)ptr;
    for (size_t count = 0; count < len; count += 16) {
        printf("0x%08lx: ", (unsigned long)(address + count));
        size_t i;
        for (i = 0; i < MIN(len - count, 16); i++)
            printf("%02x ", *(const uint8_t *)(address + count + i));
        for (; i < 16; i++)
            printf("   ");
        printf("|");
        for (i = 0; i < MIN(len - count, 16); i++) {
            char c = *(const char *)(address + count + i);
            printf("%c", isprint((unsigned char)c) ? c : '.');
        }
        printf("|\n");
    }
}

/* ---- shell commands ---- */
static int cmd_threads(int argc, char **argv) {
    thread_reap();
    dump_all_threads();
    return 0;
}

static int cmd_stats(int argc, char **argv) {
    printf("uptime            %llu ms\n", (unsigned long long)current_time_ms());
    printf("cpus online       %u\n", mp_num_online());
    printf("context switches  %lu\n", sched_stats.context_switches);
    printf("preemptions       %lu\n", sched_stats.preempts);
    printf("interrupts        %lu\n", sched_stats.irqs);
    printf("timer interrupts  %lu\n", sched_stats.timer_ticks);
    return 0;
}

static int cmd_version(int argc, char **argv) {
    printf("TinyKernel %s  project %s  target %s  platform %s  arch %s  (built %s %s)\n",
           TK_VERSION_STRING, TK_PROJECT, TK_TARGET, TK_PLATFORM, TK_ARCH, __DATE__, __TIME__);
    return 0;
}

static int cmd_reboot(int argc, char **argv) {
    platform_halt(HALT_ACTION_REBOOT, HALT_REASON_SW_RESET);
}

static int cmd_poweroff(int argc, char **argv) {
    platform_halt(HALT_ACTION_SHUTDOWN, HALT_REASON_SW_RESET);
}

static int cmd_crash(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "panic"))
        panic("crash command\n");
    if (argc > 1 && !strcmp(argv[1], "fault")) {
        volatile int *p = (volatile int *)(uintptr_t)(sizeof(void *) == 8 ? 0xdead0000beef0000ULL : 0xdeadbee0UL);
        *p = 1;
        return 0;
    }
    printf("usage: crash panic|fault\n");
    return -1;
}

static int cmd_sleep(int argc, char **argv) {
    if (argc < 2) {
        printf("usage: sleep <ms>\n");
        return -1;
    }
    thread_sleep_ms((uint32_t)strtoul(argv[1], NULL, 0));
    return 0;
}

static int cmd_dw(int argc, char **argv) {
    if (argc < 2) {
        printf("usage: dw <address> [len]\n");
        return -1;
    }
    uintptr_t addr = (uintptr_t)strtoull(argv[1], NULL, 0);
    size_t len = (argc > 2) ? (size_t)strtoul(argv[2], NULL, 0) : 64;
    hexdump((const void *)addr, len);
    return 0;
}

static int cmd_mw(int argc, char **argv) {
    if (argc < 3) {
        printf("usage: mw <address> <32 bit value>\n");
        return -1;
    }
    uintptr_t addr = (uintptr_t)strtoull(argv[1], NULL, 0);
    *(volatile uint32_t *)addr = (uint32_t)strtoul(argv[2], NULL, 0);
    return 0;
}

STATIC_COMMAND("threads", "list all threads", cmd_threads)
STATIC_COMMAND("stats", "kernel statistics", cmd_stats)
STATIC_COMMAND("version", "print version", cmd_version)
STATIC_COMMAND("reboot", "reboot the system", cmd_reboot)
STATIC_COMMAND("poweroff", "power the system off", cmd_poweroff)
STATIC_COMMAND("crash", "crash panic|fault: provoke a crash", cmd_crash)
STATIC_COMMAND("sleep", "sleep <ms>", cmd_sleep)
STATIC_COMMAND("dw", "dw <addr> [len]: dump memory words", cmd_dw)
STATIC_COMMAND("mw", "mw <addr> <val>: write a 32 bit word", cmd_mw)
