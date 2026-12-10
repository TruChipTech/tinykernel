/* TinyKernel - stdlib: number parsing, rand, qsort */
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <stdint.h>
#include <stdbool.h>
#include <tk/debug.h>

static unsigned long long parse_number(const char *s, char **endptr, int base, bool *negative,
                                       bool *overflow) {
    const char *p = s;
    unsigned long long val = 0;
    bool any = false;

    *negative = false;
    *overflow = false;
    while (isspace((unsigned char)*p))
        p++;
    if (*p == '+' || *p == '-') {
        *negative = (*p == '-');
        p++;
    }
    if ((base == 0 || base == 16) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X') &&
        isxdigit((unsigned char)p[2])) {
        p += 2;
        base = 16;
    } else if ((base == 0 || base == 2) && p[0] == '0' && (p[1] == 'b' || p[1] == 'B') &&
               (p[2] == '0' || p[2] == '1')) {
        p += 2;
        base = 2;
    } else if (base == 0) {
        base = (p[0] == '0') ? 8 : 10;
    }
    for (;; p++) {
        int d;
        if (isdigit((unsigned char)*p))
            d = *p - '0';
        else if (isalpha((unsigned char)*p))
            d = tolower((unsigned char)*p) - 'a' + 10;
        else
            break;
        if (d >= base)
            break;
        if (val > (ULLONG_MAX - (unsigned)d) / (unsigned)base)
            *overflow = true;
        val = val * (unsigned)base + (unsigned)d;
        any = true;
    }
    if (endptr)
        *endptr = (char *)(uintptr_t)(any ? p : s);
    return val;
}

unsigned long long strtoull(const char *nptr, char **endptr, int base) {
    bool neg, ovf;
    unsigned long long v = parse_number(nptr, endptr, base, &neg, &ovf);
    if (ovf)
        return ULLONG_MAX;
    return neg ? -v : v;
}

long long strtoll(const char *nptr, char **endptr, int base) {
    bool neg, ovf;
    unsigned long long v = parse_number(nptr, endptr, base, &neg, &ovf);
    if (neg)
        return (ovf || v > (unsigned long long)LLONG_MAX + 1) ? LLONG_MIN : (long long)-v;
    return (ovf || v > (unsigned long long)LLONG_MAX) ? LLONG_MAX : (long long)v;
}

unsigned long strtoul(const char *nptr, char **endptr, int base) {
    bool neg, ovf;
    unsigned long long v = parse_number(nptr, endptr, base, &neg, &ovf);
    if (ovf || v > ULONG_MAX)
        return ULONG_MAX;
    return neg ? -(unsigned long)v : (unsigned long)v;
}

long strtol(const char *nptr, char **endptr, int base) {
    long long v = strtoll(nptr, endptr, base);
    if (v > LONG_MAX)
        return LONG_MAX;
    if (v < LONG_MIN)
        return LONG_MIN;
    return (long)v;
}

int atoi(const char *num) {
    return (int)strtol(num, NULL, 10);
}

long atol(const char *num) {
    return strtol(num, NULL, 10);
}

static unsigned int randseed = 12345;

int rand_r(unsigned int *seed) {
    /* xorshift32 */
    unsigned int x = *seed ? *seed : 0x2545F491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *seed = x;
    return (int)(x & RAND_MAX);
}

int rand(void) {
    return rand_r(&randseed);
}

void srand(unsigned int seed) {
    randseed = seed;
}

static void swap_bytes(unsigned char *a, unsigned char *b, size_t size) {
    while (size--) {
        unsigned char t = *a;
        *a++ = *b;
        *b++ = t;
    }
}

/* heapsort: in place, O(n log n) worst case, no recursion (small stacks) */
static void sift_down(unsigned char *base, size_t start, size_t end, size_t size,
                      int (*compar)(const void *, const void *)) {
    size_t root = start;
    while (root * 2 + 1 <= end) {
        size_t child = root * 2 + 1;
        size_t sw = root;
        if (compar(base + sw * size, base + child * size) < 0)
            sw = child;
        if (child + 1 <= end && compar(base + sw * size, base + (child + 1) * size) < 0)
            sw = child + 1;
        if (sw == root)
            return;
        swap_bytes(base + root * size, base + sw * size, size);
        root = sw;
    }
}

void qsort(void *vbase, size_t nmemb, size_t size, int (*compar)(const void *, const void *)) {
    unsigned char *base = vbase;
    if (nmemb < 2 || size == 0)
        return;
    for (size_t start = (nmemb - 2) / 2 + 1; start-- > 0;)
        sift_down(base, start, nmemb - 1, size, compar);
    for (size_t end = nmemb - 1; end > 0; end--) {
        swap_bytes(base, base + end * size, size);
        sift_down(base, 0, end - 1, size, compar);
    }
}

void *bsearch(const void *key, const void *base, size_t nmemb, size_t size,
              int (*compar)(const void *, const void *)) {
    size_t lo = 0, hi = nmemb;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        const void *p = (const unsigned char *)base + mid * size;
        int c = compar(key, p);
        if (c == 0)
            return (void *)(uintptr_t)p;
        if (c < 0)
            hi = mid;
        else
            lo = mid + 1;
    }
    return NULL;
}

void abort(void) {
    panic("abort() called\n");
}
