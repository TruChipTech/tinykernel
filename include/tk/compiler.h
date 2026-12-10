/* TinyKernel - compiler helpers */
#pragma once

#ifndef __ASSEMBLY__
#include <stddef.h>

#define likely(x)       __builtin_expect(!!(x), 1)
#define unlikely(x)     __builtin_expect(!!(x), 0)
#define __UNUSED        __attribute__((unused))
#define __USED          __attribute__((used))
#define __PACKED        __attribute__((packed))
#define __ALIGNED(x)    __attribute__((aligned(x)))
#define __PRINTFLIKE(f, v) __attribute__((format(printf, f, v)))
#define __SECTION(x)    __attribute__((section(x)))
#define __NO_RETURN     __attribute__((noreturn))
#define __WEAK          __attribute__((weak))
#define __NO_INLINE     __attribute__((noinline))
#define __ALWAYS_INLINE __attribute__((always_inline)) inline
#define __NAKED         __attribute__((naked))
#define __WARN_UNUSED   __attribute__((warn_unused_result))

#define countof(a)      (sizeof(a) / sizeof((a)[0]))
#define containerof(ptr, type, member) \
    ((type *)((uintptr_t)(ptr) - offsetof(type, member)))

#define MIN(a, b)       (((a) < (b)) ? (a) : (b))
#define MAX(a, b)       (((a) > (b)) ? (a) : (b))
#define ROUNDUP(a, b)   (((a) + ((b) - 1)) & ~((b) - 1))
#define ROUNDDOWN(a, b) ((a) & ~((b) - 1))
#define IS_ALIGNED(a, b) (!(((uintptr_t)(a)) & (((uintptr_t)(b)) - 1)))
#define ispow2(x)       ((x) != 0 && (((x) & ((x) - 1)) == 0))
#define BIT(n)          (1UL << (n))

#define STATIC_ASSERT(e) _Static_assert(e, #e)
#endif
