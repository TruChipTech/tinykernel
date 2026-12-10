/* TinyKernel - circular byte buffer with blocking reads (interrupt safe) */
#pragma once

#include <kernel/event.h>
#include <kernel/spinlock.h>
#include <tk/types.h>

typedef struct cbuf {
    uint head, tail;
    uint len_pow2;
    char *buf;
    bool free_buf;
    event_t event;       /* signaled while data is available */
    spin_lock_t lock;
} cbuf_t;

/* len must be a power of two; one byte is kept free to tell full from empty */
status_t cbuf_initialize(cbuf_t *cbuf, size_t len);
void cbuf_initialize_etc(cbuf_t *cbuf, size_t len, void *buf);
void cbuf_destroy(cbuf_t *cbuf);
/* returns bytes written (may be short when full); safe from interrupt context */
size_t cbuf_write(cbuf_t *cbuf, const void *buf, size_t len);
/* returns bytes read; with block=true waits until at least one byte is there */
size_t cbuf_read(cbuf_t *cbuf, void *buf, size_t len, bool block);
size_t cbuf_read_timeout(cbuf_t *cbuf, void *buf, size_t len, tk_time_t timeout);
size_t cbuf_space_avail(cbuf_t *cbuf);
size_t cbuf_space_used(cbuf_t *cbuf);
void cbuf_reset(cbuf_t *cbuf);

static inline size_t cbuf_write_char(cbuf_t *cbuf, char c) { return cbuf_write(cbuf, &c, 1); }
static inline size_t cbuf_read_char(cbuf_t *cbuf, char *c, bool block) { return cbuf_read(cbuf, c, 1, block); }
