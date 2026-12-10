/* TinyKernel - RAM backed block device */
#include <lib/bio.h>
#include <tk/err.h>
#include <stdlib.h>
#include <string.h>

#define MEM_BLOCK_SIZE 512

struct membdev {
    bdev_t dev;
    uint8_t *ptr;
    bool free_ptr;
};

static ssize_t mem_read_block(bdev_t *dev, void *buf, bnum_t block, uint count) {
    struct membdev *mem = containerof(dev, struct membdev, dev);
    memcpy(buf, mem->ptr + (size_t)block * MEM_BLOCK_SIZE, (size_t)count * MEM_BLOCK_SIZE);
    return (ssize_t)count * MEM_BLOCK_SIZE;
}

static ssize_t mem_write_block(bdev_t *dev, const void *buf, bnum_t block, uint count) {
    struct membdev *mem = containerof(dev, struct membdev, dev);
    memcpy(mem->ptr + (size_t)block * MEM_BLOCK_SIZE, buf, (size_t)count * MEM_BLOCK_SIZE);
    return (ssize_t)count * MEM_BLOCK_SIZE;
}

static void mem_close(bdev_t *dev) {
    struct membdev *mem = containerof(dev, struct membdev, dev);
    if (mem->free_ptr)
        free(mem->ptr);
    free(mem);
}

status_t create_membdev(const char *name, void *ptr, size_t len) {
    len = ROUNDDOWN(len, MEM_BLOCK_SIZE);
    if (len == 0)
        return ERR_INVALID_ARGS;
    struct membdev *mem = calloc(1, sizeof(*mem));
    if (!mem)
        return ERR_NO_MEMORY;
    if (!ptr) {
        ptr = calloc(1, len);
        if (!ptr) {
            free(mem);
            return ERR_NO_MEMORY;
        }
        mem->free_ptr = true;
    }
    mem->ptr = ptr;
    bio_initialize_bdev(&mem->dev, name, MEM_BLOCK_SIZE, (bnum_t)(len / MEM_BLOCK_SIZE));
    mem->dev.read_block = mem_read_block;
    mem->dev.write_block = mem_write_block;
    mem->dev.close = mem_close;
    bio_register_device(&mem->dev);
    return NO_ERROR;
}

#if WITH_LIB_UNITTEST
#include <lib/unittest.h>

TEST(bio, membdev) {
    uint8_t buf[700], check[700];

    ASSERT_EQ(create_membdev("testdisk", NULL, 4096), NO_ERROR);
    EXPECT_TRUE(bio_open("nonexistent") == NULL);
    bdev_t *dev = bio_open("testdisk");
    ASSERT_TRUE(dev != NULL);
    EXPECT_EQ(dev->block_count, 8);
    EXPECT_EQ(dev->total_size, 4096);

    /* unaligned write spanning three blocks, read back at another skew */
    for (size_t i = 0; i < sizeof(buf); i++)
        buf[i] = (uint8_t)(i * 7);
    EXPECT_EQ(bio_write(dev, buf, 300, sizeof(buf)), (ssize_t)sizeof(buf));
    memset(check, 0xff, sizeof(check));
    EXPECT_EQ(bio_read(dev, check, 300, sizeof(check)), (ssize_t)sizeof(check));
    EXPECT_EQ(memcmp(buf, check, sizeof(buf)), 0);
    EXPECT_EQ(bio_read(dev, check, 299, 2), 2);
    EXPECT_EQ(check[0], 0);
    EXPECT_EQ(check[1], buf[0]);
    /* block interface */
    EXPECT_EQ(bio_read_block(dev, check, 1, 1), 512);
    EXPECT_EQ(memcmp(check, buf + 212, 488), 0);
    /* reads past the end are trimmed, not errors */
    EXPECT_EQ(bio_read(dev, check, 4090, 100), 6);
    EXPECT_EQ(bio_read(dev, check, 5000, 100), 0);
    EXPECT_EQ(bio_read_block(dev, check, 8, 1), 0);

    bio_unregister_device(dev);
    EXPECT_TRUE(bio_open("testdisk") == NULL);
    bio_close(dev); /* last reference: frees the device */
}
#endif
