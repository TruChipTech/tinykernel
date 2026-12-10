/* TinyKernel - basic types */
#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdarg.h>
#include <limits.h>

typedef unsigned char uchar;
typedef unsigned short ushort;
typedef unsigned int uint;
typedef unsigned long ulong;

typedef __PTRDIFF_TYPE__ ssize_t;
typedef long long off_t;

typedef int status_t;
typedef uintptr_t addr_t;
typedef uintptr_t vaddr_t;
typedef uintptr_t paddr_t;

/*
 * Kernel time: unsigned 64-bit nanoseconds since boot.  It does not wrap in
 * any practical lifetime (584 years), unlike a 32-bit millisecond counter.
 */
typedef uint64_t tk_time_t;
#define INFINITE_TIME   UINT64_MAX
#define TK_NSEC(n)      ((tk_time_t)(n))
#define TK_USEC(n)      ((tk_time_t)(n) * 1000ULL)
#define TK_MSEC(n)      ((tk_time_t)(n) * 1000000ULL)
#define TK_SEC(n)       ((tk_time_t)(n) * 1000000000ULL)
