/* TinyKernel - block device layer */
#pragma once

#include <tk/list.h>
#include <tk/types.h>

typedef uint32_t bnum_t;

typedef struct bdev {
    struct list_node node;
    volatile int ref;
    char *name;
    off_t total_size;
    size_t block_size;
    bnum_t block_count;

    /*
     * A driver must provide read_block/write_block.  The byte oriented
     * read/write default to an implementation built on the block functions
     * (handling unaligned head/tail through a bounce buffer).
     */
    ssize_t (*read)(struct bdev *, void *buf, off_t offset, size_t len);
    ssize_t (*read_block)(struct bdev *, void *buf, bnum_t block, uint count);
    ssize_t (*write)(struct bdev *, const void *buf, off_t offset, size_t len);
    ssize_t (*write_block)(struct bdev *, const void *buf, bnum_t block, uint count);
    void (*close)(struct bdev *);
} bdev_t;

/* for drivers */
void bio_initialize_bdev(bdev_t *dev, const char *name, size_t block_size, bnum_t block_count);
void bio_register_device(bdev_t *dev);
void bio_unregister_device(bdev_t *dev);

/* for users */
bdev_t *bio_open(const char *name);
void bio_close(bdev_t *dev);
ssize_t bio_read(bdev_t *dev, void *buf, off_t offset, size_t len);
ssize_t bio_read_block(bdev_t *dev, void *buf, bnum_t block, uint count);
ssize_t bio_write(bdev_t *dev, const void *buf, off_t offset, size_t len);
ssize_t bio_write_block(bdev_t *dev, const void *buf, bnum_t block, uint count);
void bio_dump_devices(void);

/* RAM backed block device; ptr == NULL allocates (zeroed) memory from the heap */
status_t create_membdev(const char *name, void *ptr, size_t len);
