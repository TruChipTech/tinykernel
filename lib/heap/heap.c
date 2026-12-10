/*
 * TinyKernel - kernel heap
 *
 * Boundary tag allocator with segregated (power of two) free lists:
 *   - allocation: bitmap lookup of a suitable bin, first fit inside it
 *   - free: O(1) coalescing with both physical neighbours
 *   - every free() verifies the chunk header and its neighbour's back link,
 *     which catches double frees, frees of bogus pointers and most buffer
 *     overruns right where they are released
 *   - protected by a priority-inheriting mutex, so a low priority thread
 *     inside malloc() can not stall a high priority one indefinitely
 *
 * Overhead is two words per allocation.
 */
#include <lib/heap.h>
#include <tk/compiler.h>
#include <tk/console_cmd.h>
#include <tk/debug.h>
#include <tk/list.h>
#include <kernel/mutex.h>
#include <kernel/thread.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

struct chunk {
    size_t prev_size;            /* size of the physically preceding chunk, 0 if first */
    size_t size;                 /* size of this chunk incl. header; bit 0 = allocated */
    struct list_node free_node;  /* only valid while free */
};

#define HEAP_ALIGN   (2 * sizeof(size_t))
#define HDR_SIZE     (2 * sizeof(size_t))
#define MIN_CHUNK    ROUNDUP(sizeof(struct chunk), HEAP_ALIGN)
#define F_ALLOCATED  ((size_t)1)
#define NUM_BINS     32
#define MAX_REGIONS  4

#define chunk_size(c)      ((c)->size & ~F_ALLOCATED)
#define chunk_is_alloc(c)  ((c)->size & F_ALLOCATED)
#define chunk_next(c)      ((struct chunk *)((uintptr_t)(c) + chunk_size(c)))
#define chunk_prev(c)      ((struct chunk *)((uintptr_t)(c) - (c)->prev_size))
#define chunk_payload(c)   ((void *)((uintptr_t)(c) + HDR_SIZE))
#define payload_chunk(p)   ((struct chunk *)((uintptr_t)(p) - HDR_SIZE))

static struct {
    struct list_node bins[NUM_BINS];
    uint32_t bin_bitmap;
    mutex_t lock;
    struct { uintptr_t start, end; } regions[MAX_REGIONS];
    unsigned nregions;
    size_t total, used, peak_used;
    unsigned long allocs, frees;
    bool initialized;
} heap;

static inline unsigned bin_index(size_t size) {
    unsigned b = (unsigned)(sizeof(size_t) * 8 - 1) - (unsigned)__builtin_clzl((unsigned long)size);
    return b >= NUM_BINS ? NUM_BINS - 1 : b;
}

static void bin_insert(struct chunk *c) {
    unsigned b = bin_index(chunk_size(c));
    list_add_head(&heap.bins[b], &c->free_node);
    heap.bin_bitmap |= (1u << b);
}

static void bin_remove(struct chunk *c) {
    unsigned b = bin_index(chunk_size(c));
    list_delete(&c->free_node);
    if (list_is_empty(&heap.bins[b]))
        heap.bin_bitmap &= ~(1u << b);
}

static struct chunk *find_fit(size_t size) {
    unsigned b = bin_index(size);
    /* the chunk's own bin may hold chunks that are slightly too small */
    struct chunk *c;
    list_for_every_entry(&heap.bins[b], c, struct chunk, free_node) {
        if (chunk_size(c) >= size)
            return c;
    }
    /* any chunk in a higher bin fits (the top bin is open ended: scan it) */
    uint32_t higher = (b + 1 < NUM_BINS) ? (heap.bin_bitmap & ~((2u << b) - 1)) : 0;
    while (higher) {
        unsigned hb = (unsigned)__builtin_ctz(higher);
        list_for_every_entry(&heap.bins[hb], c, struct chunk, free_node) {
            if (chunk_size(c) >= size)
                return c;
        }
        higher &= ~(1u << hb);
    }
    return NULL;
}

static bool ptr_in_heap(uintptr_t p) {
    for (unsigned i = 0; i < heap.nregions; i++) {
        if (p >= heap.regions[i].start + HDR_SIZE && p <= heap.regions[i].end - HDR_SIZE)
            return true;
    }
    return false;
}

void heap_add_region(void *base, size_t len) {
    uintptr_t start = ROUNDUP((uintptr_t)base, HEAP_ALIGN);
    uintptr_t end = ROUNDDOWN((uintptr_t)base + len, HEAP_ALIGN);

    if (heap.nregions >= MAX_REGIONS || end <= start || end - start < MIN_CHUNK + 2 * HDR_SIZE)
        return;

    mutex_acquire(&heap.lock);
    /* one big free chunk, terminated by an always-allocated sentinel */
    struct chunk *c = (struct chunk *)start;
    struct chunk *sentinel = (struct chunk *)(end - HDR_SIZE);
    c->prev_size = 0;
    c->size = (size_t)(end - HDR_SIZE - start);
    sentinel->prev_size = c->size;
    sentinel->size = HDR_SIZE | F_ALLOCATED;
    bin_insert(c);
    heap.regions[heap.nregions].start = start;
    heap.regions[heap.nregions].end = end;
    heap.nregions++;
    heap.total += c->size;
    mutex_release(&heap.lock);
}

extern char _end[], _end_of_ram[];

/* platforms may override this to describe their heap memory */
__WEAK void platform_heap_region(void **base, size_t *len) {
    *base = _end;
    *len = (size_t)(_end_of_ram - _end);
}

void heap_init(void) {
    for (int i = 0; i < NUM_BINS; i++)
        list_initialize(&heap.bins[i]);
    mutex_init(&heap.lock);
    heap.initialized = true;

    void *base;
    size_t len;
    platform_heap_region(&base, &len);
    heap_add_region(base, len);
    dprintf(INFO, "heap: %lu KiB at %p\n", (unsigned long)(heap.total / 1024), base);
}

void *heap_alloc(size_t size, size_t alignment) {
    if (alignment < HEAP_ALIGN)
        alignment = HEAP_ALIGN;
    if (!ispow2(alignment) || size > SIZE_MAX / 2)
        return NULL;
    ASSERT(heap.initialized);

    size_t need = ROUNDUP(size + HDR_SIZE, HEAP_ALIGN);
    if (need < MIN_CHUNK)
        need = MIN_CHUNK;
    /* worst case room for carving an aligned block out of a chunk */
    size_t search = (alignment > HEAP_ALIGN) ? need + alignment + MIN_CHUNK : need;

    mutex_acquire(&heap.lock);
    struct chunk *c = find_fit(search);
    if (!c) {
        mutex_release(&heap.lock);
        return NULL;
    }
    bin_remove(c);

    if (alignment > HEAP_ALIGN) {
        uintptr_t payload = (uintptr_t)chunk_payload(c);
        uintptr_t aligned = ROUNDUP(payload, alignment);
        if (aligned != payload) {
            /* the gap in front must be able to hold a free chunk */
            if (aligned - payload < MIN_CHUNK)
                aligned += alignment;
            size_t gap = aligned - payload;
            struct chunk *n = (struct chunk *)((uintptr_t)c + gap);
            n->size = c->size - gap;
            n->prev_size = gap;
            c->size = gap;
            chunk_next(n)->prev_size = n->size;
            bin_insert(c);
            c = n;
        }
    }

    /* give back the tail if it is big enough to be useful */
    size_t csize = c->size;
    if (csize - need >= MIN_CHUNK) {
        struct chunk *r = (struct chunk *)((uintptr_t)c + need);
        r->size = csize - need;
        r->prev_size = need;
        c->size = need;
        chunk_next(r)->prev_size = r->size;
        bin_insert(r);
    }
    heap.used += c->size;
    if (heap.used > heap.peak_used)
        heap.peak_used = heap.used;
    heap.allocs++;
    c->size |= F_ALLOCATED;
    mutex_release(&heap.lock);

    return chunk_payload(c);
}

void heap_free(void *ptr) {
    if (!ptr)
        return;

    struct chunk *c = payload_chunk(ptr);
    mutex_acquire(&heap.lock);

    if (unlikely(!IS_ALIGNED(ptr, HEAP_ALIGN) || !ptr_in_heap((uintptr_t)ptr)))
        panic("heap: free of invalid pointer %p\n", ptr);
    if (unlikely(!chunk_is_alloc(c)))
        panic("heap: double free or corrupted header at %p\n", ptr);
    size_t size = chunk_size(c);
    if (unlikely(size < MIN_CHUNK || !IS_ALIGNED(size, HEAP_ALIGN) || !ptr_in_heap((uintptr_t)c + size) ||
                 chunk_next(c)->prev_size != size))
        panic("heap: corruption detected around %p (buffer overrun?)\n", ptr);

    c->size = size;
    heap.used -= size;
    heap.frees++;
#if TK_DEBUGLEVEL > 1
    memset(ptr, 0xfe, size - HDR_SIZE);
#endif

    /* merge with the next chunk */
    struct chunk *n = chunk_next(c);
    if (!chunk_is_alloc(n)) {
        bin_remove(n);
        c->size += chunk_size(n);
    }
    /* merge with the previous chunk */
    if (c->prev_size) {
        struct chunk *p = chunk_prev(c);
        if (!chunk_is_alloc(p)) {
            bin_remove(p);
            p->size += c->size;
            c = p;
        }
    }
    chunk_next(c)->prev_size = c->size;
    bin_insert(c);

    mutex_release(&heap.lock);
}

void heap_get_stats(struct heap_stats *stats) {
    memset(stats, 0, sizeof(*stats));
    mutex_acquire(&heap.lock);
    stats->total = heap.total;
    stats->used = heap.used;
    stats->free = heap.total - heap.used;
    stats->peak_used = heap.peak_used;
    stats->allocs = heap.allocs;
    stats->frees = heap.frees;
    for (int b = 0; b < NUM_BINS; b++) {
        struct chunk *c;
        list_for_every_entry(&heap.bins[b], c, struct chunk, free_node) {
            stats->free_chunks++;
            if (chunk_size(c) > stats->max_free)
                stats->max_free = chunk_size(c);
        }
    }
    mutex_release(&heap.lock);
}

bool heap_validate(void) {
    bool ok = true;
    mutex_acquire(&heap.lock);
    size_t used = 0, total = 0;
    for (unsigned i = 0; i < heap.nregions && ok; i++) {
        struct chunk *c = (struct chunk *)heap.regions[i].start;
        struct chunk *sentinel = (struct chunk *)(heap.regions[i].end - HDR_SIZE);
        size_t prev = 0;
        bool prev_free = false;
        while (c < sentinel) {
            size_t size = chunk_size(c);
            if (size < MIN_CHUNK || !IS_ALIGNED(size, HEAP_ALIGN) || c->prev_size != prev ||
                (uintptr_t)c + size > (uintptr_t)sentinel) {
                printf("heap: bad chunk %p (size %#lx prev %#lx)\n", c, (unsigned long)c->size,
                       (unsigned long)c->prev_size);
                ok = false;
                break;
            }
            if (!chunk_is_alloc(c) && prev_free) {
                printf("heap: uncoalesced free chunks at %p\n", c);
                ok = false;
                break;
            }
            prev_free = !chunk_is_alloc(c);
            if (chunk_is_alloc(c))
                used += size;
            total += size;
            prev = size;
            c = chunk_next(c);
        }
        if (ok && (c != sentinel || sentinel->prev_size != prev)) {
            printf("heap: bad sentinel in region %u\n", i);
            ok = false;
        }
    }
    if (ok && (used != heap.used || total != heap.total)) {
        printf("heap: accounting mismatch (used %lu/%lu total %lu/%lu)\n", (unsigned long)used,
               (unsigned long)heap.used, (unsigned long)total, (unsigned long)heap.total);
        ok = false;
    }
    mutex_release(&heap.lock);
    return ok;
}

/* ---- C library entry points ---- */
void *malloc(size_t size) {
    void *p = heap_alloc(size, 0);
    if (unlikely(!p)) {
        /* exited threads may still be holding memory */
        thread_reap();
        p = heap_alloc(size, 0);
    }
    return p;
}

void *memalign(size_t boundary, size_t size) {
    return heap_alloc(size, boundary);
}

void *calloc(size_t count, size_t size) {
    if (size && count > SIZE_MAX / size)
        return NULL;
    void *p = malloc(count * size);
    if (p)
        memset(p, 0, count * size);
    return p;
}

void *realloc(void *ptr, size_t size) {
    if (!ptr)
        return malloc(size);
    if (size == 0) {
        free(ptr);
        return NULL;
    }
    size_t old = chunk_size(payload_chunk(ptr)) - HDR_SIZE;
    if (size <= old)
        return ptr;
    void *p = malloc(size);
    if (p) {
        memcpy(p, ptr, old);
        free(ptr);
    }
    return p;
}

void free(void *ptr) {
    heap_free(ptr);
}

static int cmd_heap(int argc, char **argv) {
    struct heap_stats s;
    heap_get_stats(&s);
    printf("heap: total %lu, used %lu (peak %lu), free %lu in %lu chunks, largest free %lu\n",
           (unsigned long)s.total, (unsigned long)s.used, (unsigned long)s.peak_used, (unsigned long)s.free,
           (unsigned long)s.free_chunks, (unsigned long)s.max_free);
    printf("      %lu allocations, %lu frees, consistency check: %s\n", s.allocs, s.frees,
           heap_validate() ? "ok" : "FAILED");
    return 0;
}
STATIC_COMMAND("heap", "heap statistics and consistency check", cmd_heap)
