/* TinyKernel - debug output, asserts, panic */
#pragma once

#include <tk/compiler.h>
#include <tk/types.h>

#ifndef TK_DEBUGLEVEL
#define TK_DEBUGLEVEL 1
#endif

/* debug levels */
#define CRITICAL 0
#define ALWAYS   0
#define INFO     1
#define SPEW     2

int printf(const char *fmt, ...) __PRINTFLIKE(1, 2);

#define dprintf(level, x...) do { if ((level) <= TK_DEBUGLEVEL) { printf(x); } } while (0)

void panic(const char *fmt, ...) __PRINTFLIKE(1, 2) __NO_RETURN;
void hexdump(const void *ptr, size_t len);
void hexdump8(const void *ptr, size_t len);

/* true once panic() has been entered (output paths then bypass locks) */
extern volatile int tk_panicking;

#define PANIC_UNIMPLEMENTED panic("%s unimplemented\n", __func__)

/* ASSERT is always compiled in; DEBUG_ASSERT only when TK_DEBUGLEVEL > 1 */
#define ASSERT(x) \
    do { if (unlikely(!(x))) { panic("ASSERT FAILED at (%s:%d): %s\n", __FILE__, __LINE__, #x); } } while (0)

#if TK_DEBUGLEVEL > 1
#define DEBUG_ASSERT(x) ASSERT(x)
#else
#define DEBUG_ASSERT(x) do { (void)sizeof(x); } while (0)
#endif

/* print a call trace of the current context (if the arch supports it) */
void tk_backtrace(void);
