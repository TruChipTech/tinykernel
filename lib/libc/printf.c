/*
 * TinyKernel - printf engine
 *
 * Supports: %d %i %u %x %X %o %p %s %c %%  with flags "-+ 0#", field width,
 * precision (also via '*'), and length modifiers hh h l ll z j t.
 * No floating point.
 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <limits.h>
#include <tk/types.h>

#define FLAG_LEFT   (1 << 0)
#define FLAG_PLUS   (1 << 1)
#define FLAG_SPACE  (1 << 2)
#define FLAG_ZERO   (1 << 3)
#define FLAG_ALT    (1 << 4)
#define FLAG_UPPER  (1 << 5)
#define FLAG_NEG    (1 << 6)

struct out {
    _printf_engine_output_func fn;
    void *state;
    int count;
    int err;
};

static void emit(struct out *o, const char *s, size_t len) {
    if (len == 0)
        return;
    if (o->fn(s, len, o->state) < 0)
        o->err = 1;
    o->count += (int)len;
}

static void pad(struct out *o, char c, int n) {
    char buf[16];
    memset(buf, c, sizeof(buf));
    while (n > 0) {
        int k = n > (int)sizeof(buf) ? (int)sizeof(buf) : n;
        emit(o, buf, (size_t)k);
        n -= k;
    }
}

static void emit_number(struct out *o, unsigned long long v, unsigned base, unsigned flags, int width,
                        int precision) {
    char digits[24];
    int nd = 0;
    const char *set = (flags & FLAG_UPPER) ? "0123456789ABCDEF" : "0123456789abcdef";
    char prefix[3];
    int np = 0;

    if (v == 0) {
        if (precision != 0)
            digits[nd++] = '0';
    } else {
        while (v) {
            digits[nd++] = set[v % base];
            v /= base;
        }
    }
    if (flags & FLAG_NEG)
        prefix[np++] = '-';
    else if (flags & FLAG_PLUS)
        prefix[np++] = '+';
    else if (flags & FLAG_SPACE)
        prefix[np++] = ' ';
    if ((flags & FLAG_ALT) && base == 16) {
        prefix[np++] = '0';
        prefix[np++] = (flags & FLAG_UPPER) ? 'X' : 'x';
    } else if ((flags & FLAG_ALT) && base == 8 && (nd == 0 || digits[nd - 1] != '0')) {
        prefix[np++] = '0';
    }

    int zeros = 0;
    if (precision >= 0) {
        if (precision > nd)
            zeros = precision - nd;
    } else if ((flags & FLAG_ZERO) && !(flags & FLAG_LEFT)) {
        if (width > nd + np)
            zeros = width - nd - np;
    }
    int total = np + zeros + nd;

    if (!(flags & FLAG_LEFT))
        pad(o, ' ', width - total);
    emit(o, prefix, (size_t)np);
    pad(o, '0', zeros);
    char rev[24];
    for (int i = 0; i < nd; i++)
        rev[i] = digits[nd - 1 - i];
    emit(o, rev, (size_t)nd);
    if (flags & FLAG_LEFT)
        pad(o, ' ', width - total);
}

int _printf_engine(_printf_engine_output_func out, void *state, const char *fmt, va_list ap) {
    struct out o = { out, state, 0, 0 };

    for (;;) {
        /* literal run */
        const char *s = fmt;
        while (*fmt && *fmt != '%')
            fmt++;
        emit(&o, s, (size_t)(fmt - s));
        if (!*fmt)
            break;
        fmt++; /* skip % */

        unsigned flags = 0;
        int width = 0, precision = -1;
        enum { L_INT, L_CHAR, L_SHORT, L_LONG, L_LLONG, L_SIZE, L_MAX, L_PTRDIFF } len = L_INT;

        for (;; fmt++) {
            if (*fmt == '-') flags |= FLAG_LEFT;
            else if (*fmt == '+') flags |= FLAG_PLUS;
            else if (*fmt == ' ') flags |= FLAG_SPACE;
            else if (*fmt == '0') flags |= FLAG_ZERO;
            else if (*fmt == '#') flags |= FLAG_ALT;
            else break;
        }
        if (*fmt == '*') {
            width = va_arg(ap, int);
            if (width < 0) {
                flags |= FLAG_LEFT;
                width = -width;
            }
            fmt++;
        } else {
            while (*fmt >= '0' && *fmt <= '9')
                width = width * 10 + (*fmt++ - '0');
        }
        if (*fmt == '.') {
            fmt++;
            precision = 0;
            if (*fmt == '*') {
                precision = va_arg(ap, int);
                fmt++;
            } else {
                while (*fmt >= '0' && *fmt <= '9')
                    precision = precision * 10 + (*fmt++ - '0');
            }
        }
        switch (*fmt) {
            case 'h':
                fmt++;
                if (*fmt == 'h') { len = L_CHAR; fmt++; } else len = L_SHORT;
                break;
            case 'l':
                fmt++;
                if (*fmt == 'l') { len = L_LLONG; fmt++; } else len = L_LONG;
                break;
            case 'z': len = L_SIZE; fmt++; break;
            case 'j': len = L_MAX; fmt++; break;
            case 't': len = L_PTRDIFF; fmt++; break;
            default: break;
        }

        char c = *fmt;
        if (!c)
            break;
        fmt++;

        switch (c) {
            case 'd':
            case 'i': {
                long long v;
                switch (len) {
                    case L_CHAR: v = (signed char)va_arg(ap, int); break;
                    case L_SHORT: v = (short)va_arg(ap, int); break;
                    case L_LONG: v = va_arg(ap, long); break;
                    case L_LLONG: v = va_arg(ap, long long); break;
                    case L_SIZE: v = va_arg(ap, ssize_t); break;
                    case L_MAX: v = va_arg(ap, intmax_t); break;
                    case L_PTRDIFF: v = va_arg(ap, ptrdiff_t); break;
                    default: v = va_arg(ap, int); break;
                }
                unsigned long long u = (unsigned long long)v;
                if (v < 0) {
                    flags |= FLAG_NEG;
                    u = 0 - u;
                }
                emit_number(&o, u, 10, flags, width, precision);
                break;
            }
            case 'u':
            case 'x':
            case 'X':
            case 'o': {
                unsigned long long u;
                switch (len) {
                    case L_CHAR: u = (unsigned char)va_arg(ap, unsigned int); break;
                    case L_SHORT: u = (unsigned short)va_arg(ap, unsigned int); break;
                    case L_LONG: u = va_arg(ap, unsigned long); break;
                    case L_LLONG: u = va_arg(ap, unsigned long long); break;
                    case L_SIZE: u = va_arg(ap, size_t); break;
                    case L_MAX: u = va_arg(ap, uintmax_t); break;
                    case L_PTRDIFF: u = (unsigned long long)va_arg(ap, ptrdiff_t); break;
                    default: u = va_arg(ap, unsigned int); break;
                }
                flags &= ~(unsigned)(FLAG_PLUS | FLAG_SPACE);
                if (c == 'X')
                    flags |= FLAG_UPPER;
                if (u == 0)
                    flags &= ~(unsigned)FLAG_ALT;
                emit_number(&o, u, c == 'u' ? 10 : (c == 'o' ? 8 : 16), flags, width, precision);
                break;
            }
            case 'p':
                emit_number(&o, (uintptr_t)va_arg(ap, void *), 16, (flags & FLAG_LEFT) | FLAG_ALT, width,
                            -1);
                break;
            case 'c': {
                char ch = (char)va_arg(ap, int);
                if (!(flags & FLAG_LEFT))
                    pad(&o, ' ', width - 1);
                emit(&o, &ch, 1);
                if (flags & FLAG_LEFT)
                    pad(&o, ' ', width - 1);
                break;
            }
            case 's': {
                const char *str = va_arg(ap, const char *);
                if (!str)
                    str = "<null>";
                size_t n = (precision >= 0) ? strnlen(str, (size_t)precision) : strlen(str);
                if (!(flags & FLAG_LEFT))
                    pad(&o, ' ', width - (int)n);
                emit(&o, str, n);
                if (flags & FLAG_LEFT)
                    pad(&o, ' ', width - (int)n);
                break;
            }
            case '%':
                emit(&o, "%", 1);
                break;
            default:
                /* unknown conversion: print it verbatim */
                emit(&o, "%", 1);
                emit(&o, &c, 1);
                break;
        }
    }
    return o.err ? -1 : o.count;
}

struct sn_state {
    char *buf;
    size_t len;
    size_t pos;
};

static int sn_out(const char *str, size_t len, void *state) {
    struct sn_state *s = state;
    for (size_t i = 0; i < len; i++) {
        if (s->pos + 1 < s->len)
            s->buf[s->pos] = str[i];
        s->pos++;
    }
    return (int)len;
}

int vsnprintf(char *str, size_t len, const char *fmt, va_list ap) {
    struct sn_state s = { str, len, 0 };
    int ret = _printf_engine(sn_out, &s, fmt, ap);
    if (len)
        str[s.pos < len ? s.pos : len - 1] = 0;
    return ret;
}

int snprintf(char *str, size_t len, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int ret = vsnprintf(str, len, fmt, ap);
    va_end(ap);
    return ret;
}

int sprintf(char *str, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int ret = vsnprintf(str, INT_MAX, fmt, ap);
    va_end(ap);
    return ret;
}
