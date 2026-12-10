/*
 * TinyKernel - 64-bit integer division helpers for MIPS32
 *
 * gcc calls these for 64-bit '/' and '%' on a 32-bit target (and for
 * __builtin_popcount, which MIPS32 has no instruction for).  They normally
 * come from libgcc, but the libgcc of the common mips-linux-gnu toolchains
 * is position independent "abicalls" code that can not be linked into a
 * non-PIC kernel image, so the port carries its own.
 */
#include <tk/compiler.h>
#include <tk/types.h>

uint64_t __udivmoddi4(uint64_t n, uint64_t d, uint64_t *rem);
uint64_t __udivdi3(uint64_t n, uint64_t d);
uint64_t __umoddi3(uint64_t n, uint64_t d);
int64_t __divdi3(int64_t n, int64_t d);
int64_t __moddi3(int64_t n, int64_t d);
int __popcountsi2(uint32_t v);
int __popcountdi2(uint64_t v);

uint64_t __udivmoddi4(uint64_t n, uint64_t d, uint64_t *rem) {
    uint64_t q = 0;

    if (d == 0) { /* undefined; behave like the hardware divide: no trap */
        if (rem)
            *rem = n;
        return ~0ULL;
    }
    if ((n >> 32) == 0 && (d >> 32) == 0) {
        /* the common case fits the hardware divider */
        uint32_t n32 = (uint32_t)n, d32 = (uint32_t)d;
        if (rem)
            *rem = n32 % d32;
        return n32 / d32;
    }
    if (d > n) {
        if (rem)
            *rem = n;
        return 0;
    }

    /* shift-subtract, starting with the divisor aligned to the dividend */
    int shift = __builtin_clzll(d) - __builtin_clzll(n);
    d <<= shift;
    for (; shift >= 0; shift--) {
        q <<= 1;
        if (n >= d) {
            n -= d;
            q |= 1;
        }
        d >>= 1;
    }
    if (rem)
        *rem = n;
    return q;
}

uint64_t __udivdi3(uint64_t n, uint64_t d) {
    return __udivmoddi4(n, d, NULL);
}

uint64_t __umoddi3(uint64_t n, uint64_t d) {
    uint64_t r;
    __udivmoddi4(n, d, &r);
    return r;
}

int64_t __divdi3(int64_t n, int64_t d) {
    bool neg = (n < 0) != (d < 0);
    uint64_t un = (n < 0) ? 0 - (uint64_t)n : (uint64_t)n;
    uint64_t ud = (d < 0) ? 0 - (uint64_t)d : (uint64_t)d;
    uint64_t q = __udivmoddi4(un, ud, NULL);
    return (int64_t)(neg ? 0 - q : q);
}

int64_t __moddi3(int64_t n, int64_t d) {
    uint64_t un = (n < 0) ? 0 - (uint64_t)n : (uint64_t)n;
    uint64_t ud = (d < 0) ? 0 - (uint64_t)d : (uint64_t)d;
    uint64_t r;
    __udivmoddi4(un, ud, &r);
    return (int64_t)((n < 0) ? 0 - r : r);
}

int __popcountsi2(uint32_t v) {
    v = v - ((v >> 1) & 0x55555555u);
    v = (v & 0x33333333u) + ((v >> 2) & 0x33333333u);
    v = (v + (v >> 4)) & 0x0f0f0f0fu;
    return (int)((v * 0x01010101u) >> 24);
}

int __popcountdi2(uint64_t v) {
    return __popcountsi2((uint32_t)v) + __popcountsi2((uint32_t)(v >> 32));
}
