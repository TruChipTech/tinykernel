/* TinyKernel - string and memory functions */
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <ctype.h>

typedef unsigned long word_t;
#define WSIZE sizeof(word_t)
#define WMASK (WSIZE - 1)

void *memcpy(void *dest, const void *src, size_t n) {
    unsigned char *d = dest;
    const unsigned char *s = src;

    /* word at a time when both pointers share alignment */
    if ((((uintptr_t)d ^ (uintptr_t)s) & WMASK) == 0) {
        while (n && ((uintptr_t)d & WMASK)) {
            *d++ = *s++;
            n--;
        }
        word_t *dw = (word_t *)(void *)d;
        const word_t *sw = (const word_t *)(const void *)s;
        while (n >= WSIZE) {
            *dw++ = *sw++;
            n -= WSIZE;
        }
        d = (unsigned char *)dw;
        s = (const unsigned char *)sw;
    }
    while (n--)
        *d++ = *s++;
    return dest;
}

void *memmove(void *dest, const void *src, size_t n) {
    unsigned char *d = dest;
    const unsigned char *s = src;
    if (d == s || n == 0)
        return dest;
    if (d < s || d >= s + n)
        return memcpy(dest, src, n);
    /* overlapping, copy backwards */
    d += n;
    s += n;
    while (n--)
        *--d = *--s;
    return dest;
}

void *memset(void *s, int c, size_t n) {
    unsigned char *p = s;
    while (n && ((uintptr_t)p & WMASK)) {
        *p++ = (unsigned char)c;
        n--;
    }
    if (n >= WSIZE) {
        word_t w = (unsigned char)c;
        w |= w << 8;
        w |= w << 16;
#if __SIZEOF_LONG__ == 8
        w |= w << 32;
#endif
        word_t *pw = (word_t *)(void *)p;
        while (n >= WSIZE) {
            *pw++ = w;
            n -= WSIZE;
        }
        p = (unsigned char *)pw;
    }
    while (n--)
        *p++ = (unsigned char)c;
    return s;
}

int memcmp(const void *s1, const void *s2, size_t n) {
    const unsigned char *a = s1, *b = s2;
    for (; n; n--, a++, b++) {
        if (*a != *b)
            return *a - *b;
    }
    return 0;
}

void *memchr(const void *s, int c, size_t n) {
    const unsigned char *p = s;
    for (; n; n--, p++) {
        if (*p == (unsigned char)c)
            return (void *)(uintptr_t)p;
    }
    return NULL;
}

size_t strlen(const char *s) {
    const char *p = s;
    while (*p)
        p++;
    return (size_t)(p - s);
}

size_t strnlen(const char *s, size_t maxlen) {
    size_t i = 0;
    while (i < maxlen && s[i])
        i++;
    return i;
}

char *strcpy(char *dest, const char *src) {
    char *d = dest;
    while ((*d++ = *src++))
        ;
    return dest;
}

char *strncpy(char *dest, const char *src, size_t n) {
    size_t i;
    for (i = 0; i < n && src[i]; i++)
        dest[i] = src[i];
    for (; i < n; i++)
        dest[i] = 0;
    return dest;
}

size_t strlcpy(char *dest, const char *src, size_t size) {
    size_t len = strlen(src);
    if (size) {
        size_t n = (len >= size) ? size - 1 : len;
        memcpy(dest, src, n);
        dest[n] = 0;
    }
    return len;
}

size_t strlcat(char *dest, const char *src, size_t size) {
    size_t dlen = strnlen(dest, size);
    if (dlen == size)
        return size + strlen(src);
    return dlen + strlcpy(dest + dlen, src, size - dlen);
}

char *strcat(char *dest, const char *src) {
    strcpy(dest + strlen(dest), src);
    return dest;
}

int strcmp(const char *s1, const char *s2) {
    while (*s1 && *s1 == *s2) {
        s1++;
        s2++;
    }
    return (unsigned char)*s1 - (unsigned char)*s2;
}

int strncmp(const char *s1, const char *s2, size_t n) {
    for (; n; n--, s1++, s2++) {
        if (*s1 != *s2 || !*s1)
            return (unsigned char)*s1 - (unsigned char)*s2;
    }
    return 0;
}

int strcasecmp(const char *s1, const char *s2) {
    while (*s1 && tolower((unsigned char)*s1) == tolower((unsigned char)*s2)) {
        s1++;
        s2++;
    }
    return tolower((unsigned char)*s1) - tolower((unsigned char)*s2);
}

char *strchr(const char *s, int c) {
    for (;; s++) {
        if (*s == (char)c)
            return (char *)(uintptr_t)s;
        if (!*s)
            return NULL;
    }
}

char *strrchr(const char *s, int c) {
    const char *last = NULL;
    for (;; s++) {
        if (*s == (char)c)
            last = s;
        if (!*s)
            return (char *)(uintptr_t)last;
    }
}

char *strstr(const char *haystack, const char *needle) {
    size_t n = strlen(needle);
    if (!n)
        return (char *)(uintptr_t)haystack;
    for (; *haystack; haystack++) {
        if (*haystack == *needle && !strncmp(haystack, needle, n))
            return (char *)(uintptr_t)haystack;
    }
    return NULL;
}

size_t strspn(const char *s, const char *accept) {
    size_t n = 0;
    while (s[n] && strchr(accept, s[n]))
        n++;
    return n;
}

size_t strcspn(const char *s, const char *reject) {
    size_t n = 0;
    while (s[n] && !strchr(reject, s[n]))
        n++;
    return n;
}

char *strtok_r(char *str, const char *delim, char **saveptr) {
    if (!str)
        str = *saveptr;
    str += strspn(str, delim);
    if (!*str) {
        *saveptr = str;
        return NULL;
    }
    char *end = str + strcspn(str, delim);
    if (*end)
        *end++ = 0;
    *saveptr = end;
    return str;
}

char *strdup(const char *s) {
    size_t len = strlen(s) + 1;
    char *d = malloc(len);
    if (d)
        memcpy(d, s, len);
    return d;
}
