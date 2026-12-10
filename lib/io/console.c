/*
 * TinyKernel - console input/output
 *
 * Output is polled and serialized by a spinlock so lines from different
 * cpus/threads do not interleave.  Input is interrupt driven: uart drivers
 * push received characters into a ring buffer.
 */
#include <lib/io.h>
#include <kernel/event.h>
#include <kernel/spinlock.h>
#include <platform.h>
#include <stdio.h>
#include <string.h>
#include <tk/debug.h>
#include <tk/err.h>

#ifndef CONSOLE_RX_BUF_SIZE
#define CONSOLE_RX_BUF_SIZE 64
#endif

static spin_lock_t out_lock = SPIN_LOCK_INITIAL_VALUE;

static struct {
    char buf[CONSOLE_RX_BUF_SIZE];
    volatile unsigned head, tail;
    event_t event;
    spin_lock_t lock;
} rx = { .event = EVENT_INITIAL_VALUE(rx.event, false, 0) };

static void out_raw(const char *str, size_t len) {
    for (size_t i = 0; i < len; i++) {
        if (str[i] == '\n')
            platform_dputc('\r');
        platform_dputc(str[i]);
    }
}

void console_write(const char *str, size_t len) {
    if (tk_panicking) {
        /* the lock may be held by the context that panicked */
        out_raw(str, len);
        return;
    }
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&out_lock, state);
    out_raw(str, len);
    spin_unlock_irqrestore(&out_lock, state);
}

static int printf_out(const char *str, size_t len, void *state) {
    out_raw(str, len);
    return (int)len;
}

int vprintf(const char *fmt, va_list ap) {
    int ret;
    if (tk_panicking)
        return _printf_engine(printf_out, NULL, fmt, ap);
    /* hold the lock across the whole message so it comes out in one piece */
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&out_lock, state);
    ret = _printf_engine(printf_out, NULL, fmt, ap);
    spin_unlock_irqrestore(&out_lock, state);
    return ret;
}

int printf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int ret = vprintf(fmt, ap);
    va_end(ap);
    return ret;
}

int puts(const char *s) {
    console_write(s, strlen(s));
    console_write("\n", 1);
    return 0;
}

int putchar(int c) {
    char ch = (char)c;
    console_write(&ch, 1);
    return c;
}

void console_rx_push(char c) {
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&rx.lock, state);
    unsigned next = (rx.head + 1) % CONSOLE_RX_BUF_SIZE;
    if (next != rx.tail) { /* drop input when full */
        rx.buf[rx.head] = c;
        rx.head = next;
    }
    spin_unlock_irqrestore(&rx.lock, state);
    event_signal(&rx.event);
}

status_t console_getc(char *c, tk_time_t timeout) {
    for (;;) {
        spin_lock_saved_state_t state;
        spin_lock_irqsave(&rx.lock, state);
        if (rx.head != rx.tail) {
            *c = rx.buf[rx.tail];
            rx.tail = (rx.tail + 1) % CONSOLE_RX_BUF_SIZE;
            spin_unlock_irqrestore(&rx.lock, state);
            return NO_ERROR;
        }
        event_unsignal(&rx.event);
        spin_unlock_irqrestore(&rx.lock, state);

        status_t err = event_wait_timeout(&rx.event, timeout);
        if (err < 0)
            return err;
    }
}

int getchar(void) {
    char c;
    if (console_getc(&c, INFINITE_TIME) < 0)
        return EOF;
    return (unsigned char)c;
}

__WEAK int platform_dgetc(char *c) {
    return -1;
}
