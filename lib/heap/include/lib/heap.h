/* TinyKernel - kernel heap */
#pragma once

#include <tk/types.h>

struct heap_stats {
    size_t total;         /* bytes managed */
    size_t used;          /* bytes allocated, including headers */
    size_t free;          /* bytes free */
    size_t max_free;      /* largest free chunk */
    size_t peak_used;     /* high water mark of 'used' */
    size_t free_chunks;
    unsigned long allocs; /* lifetime counters */
    unsigned long frees;
};

void heap_init(void);
/* weak default: everything between the end of the image and the end of RAM */
void platform_heap_region(void **base, size_t *len);
/* add another memory region to the heap */
void heap_add_region(void *base, size_t len);
void *heap_alloc(size_t size, size_t alignment);
void heap_free(void *ptr);
void heap_get_stats(struct heap_stats *stats);
/* walk every chunk and check consistency; returns false on corruption */
bool heap_validate(void);
