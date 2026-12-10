/* TinyKernel - heap tests */
#include <lib/unittest.h>
#include <lib/heap.h>
#include <stdlib.h>
#include <string.h>

TEST(heap, basic) {
    struct heap_stats before, after;
    heap_get_stats(&before);

    void *a = malloc(1);
    void *b = malloc(100);
    void *c = calloc(4, 25);
    ASSERT_TRUE(a && b && c);
    EXPECT_TRUE(a != b && b != c);
    EXPECT_TRUE(IS_ALIGNED(a, 2 * sizeof(void *)));
    for (int i = 0; i < 100; i++)
        EXPECT_EQ(((unsigned char *)c)[i], 0);
    memset(b, 0x5a, 100);

    b = realloc(b, 300);
    ASSERT_TRUE(b != NULL);
    for (int i = 0; i < 100; i++)
        EXPECT_EQ(((unsigned char *)b)[i], 0x5a);

    free(a);
    free(b);
    free(c);
    free(NULL);

    heap_get_stats(&after);
    EXPECT_EQ(before.used, after.used);
    EXPECT_TRUE(heap_validate());
    /* an impossible request fails cleanly */
    EXPECT_TRUE(malloc(before.total + 1) == NULL);
    EXPECT_TRUE(calloc((size_t)-1, 16) == NULL);
}

TEST(heap, memalign) {
    for (size_t align = 16; align <= 1024; align *= 2) {
        void *p = memalign(align, 24);
        void *q = memalign(align, 1);
        ASSERT_TRUE(p && q);
        EXPECT_TRUE(IS_ALIGNED(p, align));
        EXPECT_TRUE(IS_ALIGNED(q, align));
        memset(p, 0xff, 24);
        free(p);
        free(q);
    }
    EXPECT_TRUE(heap_validate());
}

/* random allocate/free pattern, verifying that contents survive */
TEST(heap, stress) {
    enum { SLOTS = 24 };
    static void *ptr[SLOTS];
    static unsigned short len[SLOTS];
    struct heap_stats before, after;
    unsigned seed = 0xbeef;

    heap_get_stats(&before);
    size_t max = before.max_free / (SLOTS * 4);
    if (max > 2000)
        max = 2000;
    if (max < 8)
        max = 8;

    memset(ptr, 0, sizeof(ptr));
    for (int iter = 0; iter < 2000; iter++) {
        int i = rand_r(&seed) % SLOTS;
        if (ptr[i]) {
            unsigned char *p = ptr[i];
            for (size_t k = 0; k < len[i]; k++) {
                if (p[k] != (unsigned char)(i + k)) {
                    EXPECT_EQ(p[k], (unsigned char)(i + k));
                    return;
                }
            }
            free(ptr[i]);
            ptr[i] = NULL;
        } else {
            len[i] = (unsigned short)(1 + (size_t)rand_r(&seed) % max);
            unsigned char *p = (iter % 7 == 0) ? memalign(64, len[i]) : malloc(len[i]);
            ASSERT_TRUE(p != NULL);
            for (size_t k = 0; k < len[i]; k++)
                p[k] = (unsigned char)(i + k);
            ptr[i] = p;
        }
    }
    EXPECT_TRUE(heap_validate());
    for (int i = 0; i < SLOTS; i++)
        free(ptr[i]);
    heap_get_stats(&after);
    EXPECT_EQ(before.used, after.used);
    /* everything coalesced back: the largest block is as big as before */
    EXPECT_EQ(before.max_free, after.max_free);
    EXPECT_TRUE(heap_validate());
}
