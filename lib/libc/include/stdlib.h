#pragma once
#include <stddef.h>
#include <tk/compiler.h>

void *malloc(size_t size);
void *calloc(size_t count, size_t size);
void *realloc(void *ptr, size_t size);
void *memalign(size_t boundary, size_t size);
void free(void *ptr);

int atoi(const char *num);
long atol(const char *num);
long strtol(const char *nptr, char **endptr, int base);
unsigned long strtoul(const char *nptr, char **endptr, int base);
long long strtoll(const char *nptr, char **endptr, int base);
unsigned long long strtoull(const char *nptr, char **endptr, int base);

#define RAND_MAX 0x7fffffff
int rand(void);
void srand(unsigned int seed);
int rand_r(unsigned int *seed);

void qsort(void *base, size_t nmemb, size_t size, int (*compar)(const void *, const void *));
void *bsearch(const void *key, const void *base, size_t nmemb, size_t size,
              int (*compar)(const void *, const void *));

static inline int abs(int i) { return i < 0 ? -i : i; }
void abort(void) __NO_RETURN;
