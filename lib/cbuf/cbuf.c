/* TinyKernel - circular byte buffer */
#include <lib/cbuf.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <stdlib.h>
#include <string.h>

#define MASK(c) ((1u << (c)->len_pow2) - 1)

void cbuf_initialize_etc(cbuf_t *cbuf, size_t len, void *buf) {
    ASSERT(ispow2(len) && len >= 2);
    cbuf->head = cbuf->tail = 0;
    cbuf->len_pow2 = (uint)__builtin_ctzl(len);
    cbuf->buf = buf;
    cbuf->free_buf = false;
    event_init(&cbuf->event, false, 0);
    spin_lock_init(&cbuf->lock);
}

status_t cbuf_initialize(cbuf_t *cbuf, size_t len) {
    void *buf = malloc(len);
    if (!buf)
        return ERR_NO_MEMORY;
    cbuf_initialize_etc(cbuf, len, buf);
    cbuf->free_buf = true;
    return NO_ERROR;
}

void cbuf_destroy(cbuf_t *cbuf) {
    event_destroy(&cbuf->event);
    if (cbuf->free_buf)
        free(cbuf->buf);
    cbuf->buf = NULL;
}

static inline size_t used(const cbuf_t *cbuf) {
    return (cbuf->head - cbuf->tail) & MASK(cbuf);
}

size_t cbuf_space_used(cbuf_t *cbuf) {
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&cbuf->lock, state);
    size_t n = used(cbuf);
    spin_unlock_irqrestore(&cbuf->lock, state);
    return n;
}

size_t cbuf_space_avail(cbuf_t *cbuf) {
    return MASK(cbuf) - cbuf_space_used(cbuf);
}

void cbuf_reset(cbuf_t *cbuf) {
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&cbuf->lock, state);
    cbuf->head = cbuf->tail = 0;
    event_unsignal(&cbuf->event);
    spin_unlock_irqrestore(&cbuf->lock, state);
}

size_t cbuf_write(cbuf_t *cbuf, const void *_buf, size_t len) {
    const char *buf = _buf;
    spin_lock_saved_state_t state;
    spin_lock_irqsave(&cbuf->lock, state);

    size_t space = MASK(cbuf) - used(cbuf);
    if (len > space)
        len = space;
    size_t pos = 0;
    while (pos < len) {
        /* contiguous run up to the end of the buffer */
        size_t run = MIN(len - pos, (size_t)(MASK(cbuf) + 1 - cbuf->head));
        memcpy(cbuf->buf + cbuf->head, buf + pos, run);
        cbuf->head = (uint)((cbuf->head + run) & MASK(cbuf));
        pos += run;
    }
    bool wake = len > 0;
    spin_unlock_irqrestore(&cbuf->lock, state);
    if (wake)
        event_signal(&cbuf->event);
    return len;
}

size_t cbuf_read_timeout(cbuf_t *cbuf, void *_buf, size_t len, tk_time_t timeout) {
    char *buf = _buf;
    for (;;) {
        spin_lock_saved_state_t state;
        spin_lock_irqsave(&cbuf->lock, state);
        size_t avail = used(cbuf);
        if (avail > 0) {
            if (len > avail)
                len = avail;
            size_t pos = 0;
            while (pos < len) {
                size_t run = MIN(len - pos, (size_t)(MASK(cbuf) + 1 - cbuf->tail));
                if (buf)
                    memcpy(buf + pos, cbuf->buf + cbuf->tail, run);
                cbuf->tail = (uint)((cbuf->tail + run) & MASK(cbuf));
                pos += run;
            }
            if (used(cbuf) == 0)
                event_unsignal(&cbuf->event);
            spin_unlock_irqrestore(&cbuf->lock, state);
            return len;
        }
        event_unsignal(&cbuf->event);
        spin_unlock_irqrestore(&cbuf->lock, state);
        if (timeout == 0 || event_wait_timeout(&cbuf->event, timeout) < 0)
            return 0;
    }
}

size_t cbuf_read(cbuf_t *cbuf, void *buf, size_t len, bool block) {
    return cbuf_read_timeout(cbuf, buf, len, block ? INFINITE_TIME : 0);
}

#if WITH_LIB_UNITTEST
#include <lib/unittest.h>
#include <kernel/thread.h>

static cbuf_t test_cbuf;

static int cbuf_writer(void *arg) {
    for (int i = 0; i < 200; i++) {
        char c = (char)i;
        while (cbuf_write(&test_cbuf, &c, 1) == 0)
            thread_yield();
    }
    return 0;
}

TEST(cbuf, basic) {
    char tmp[32];
    ASSERT_EQ(cbuf_initialize(&test_cbuf, 16), NO_ERROR);
    EXPECT_EQ(cbuf_space_avail(&test_cbuf), 15);
    EXPECT_EQ(cbuf_read(&test_cbuf, tmp, sizeof(tmp), false), 0);
    EXPECT_EQ(cbuf_write(&test_cbuf, "0123456789", 10), 10);
    EXPECT_EQ(cbuf_write(&test_cbuf, "abcdefghij", 10), 5); /* short write when full */
    EXPECT_EQ(cbuf_space_used(&test_cbuf), 15);
    EXPECT_EQ(cbuf_read(&test_cbuf, tmp, 12, false), 12);
    EXPECT_EQ(memcmp(tmp, "0123456789ab", 12), 0);
    EXPECT_EQ(cbuf_write(&test_cbuf, "XYZXYZXYZ", 9), 9);   /* wraps around */
    EXPECT_EQ(cbuf_read(&test_cbuf, tmp, sizeof(tmp), false), 12);
    EXPECT_EQ(memcmp(tmp, "cdeXYZXYZXYZ", 12), 0);
    EXPECT_EQ(cbuf_read_timeout(&test_cbuf, tmp, 1, TK_MSEC(5)), 0);

    /* blocking reader against a writer thread */
    thread_t *t = thread_create("cbuf writer", cbuf_writer, NULL, DEFAULT_PRIORITY, 0);
    ASSERT_TRUE(t != NULL);
    thread_resume(t);
    for (int i = 0; i < 200; i++) {
        char c;
        ASSERT_EQ(cbuf_read_timeout(&test_cbuf, &c, 1, TK_SEC(5)), 1);
        EXPECT_EQ((unsigned char)c, (unsigned char)i);
    }
    EXPECT_EQ(thread_join(t, NULL, TK_SEC(5)), NO_ERROR);
    cbuf_destroy(&test_cbuf);
}
#endif
