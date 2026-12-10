/* TinyKernel - block device layer */
#include <lib/bio.h>
#include <kernel/mutex.h>
#include <tk/console_cmd.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct list_node bdevs = LIST_INITIAL_VALUE(bdevs);
static mutex_t bdev_lock = MUTEX_INITIAL_VALUE(bdev_lock);

/* clamp [offset, offset+len) to the device; returns the usable length */
static size_t trim_range(const bdev_t *dev, off_t offset, size_t len) {
    if (offset < 0 || offset >= dev->total_size)
        return 0;
    if ((off_t)len > dev->total_size - offset)
        len = (size_t)(dev->total_size - offset);
    return len;
}

static ssize_t bio_default_read(bdev_t *dev, void *_buf, off_t offset, size_t len) {
    uint8_t *buf = _buf;
    size_t done = 0;
    uint8_t *bounce = NULL;
    ssize_t err = NO_ERROR;
    bnum_t block = (bnum_t)(offset / dev->block_size);
    size_t skew = (size_t)(offset % dev->block_size);

    if (skew || (len % dev->block_size)) {
        bounce = malloc(dev->block_size);
        if (!bounce)
            return ERR_NO_MEMORY;
    }
    /* partial first block */
    if (skew) {
        err = dev->read_block(dev, bounce, block, 1);
        if (err < 0)
            goto out;
        size_t n = MIN(dev->block_size - skew, len);
        memcpy(buf, bounce + skew, n);
        done += n;
        block++;
    }
    /* whole blocks */
    uint count = (uint)((len - done) / dev->block_size);
    if (count) {
        err = dev->read_block(dev, buf + done, block, count);
        if (err < 0)
            goto out;
        done += (size_t)count * dev->block_size;
        block += count;
    }
    /* partial last block */
    if (done < len) {
        err = dev->read_block(dev, bounce, block, 1);
        if (err < 0)
            goto out;
        memcpy(buf + done, bounce, len - done);
        done = len;
    }
out:
    free(bounce);
    return err < 0 ? err : (ssize_t)done;
}

static ssize_t bio_default_write(bdev_t *dev, const void *_buf, off_t offset, size_t len) {
    const uint8_t *buf = _buf;
    size_t done = 0;
    uint8_t *bounce = NULL;
    ssize_t err = NO_ERROR;
    bnum_t block = (bnum_t)(offset / dev->block_size);
    size_t skew = (size_t)(offset % dev->block_size);

    if (skew || (len % dev->block_size)) {
        bounce = malloc(dev->block_size);
        if (!bounce)
            return ERR_NO_MEMORY;
    }
    /* partial blocks are read-modify-write */
    if (skew) {
        err = dev->read_block(dev, bounce, block, 1);
        if (err < 0)
            goto out;
        size_t n = MIN(dev->block_size - skew, len);
        memcpy(bounce + skew, buf, n);
        err = dev->write_block(dev, bounce, block, 1);
        if (err < 0)
            goto out;
        done += n;
        block++;
    }
    uint count = (uint)((len - done) / dev->block_size);
    if (count) {
        err = dev->write_block(dev, buf + done, block, count);
        if (err < 0)
            goto out;
        done += (size_t)count * dev->block_size;
        block += count;
    }
    if (done < len) {
        err = dev->read_block(dev, bounce, block, 1);
        if (err < 0)
            goto out;
        memcpy(bounce, buf + done, len - done);
        err = dev->write_block(dev, bounce, block, 1);
        if (err < 0)
            goto out;
        done = len;
    }
out:
    free(bounce);
    return err < 0 ? err : (ssize_t)done;
}

static ssize_t bio_no_block_io(bdev_t *dev, void *buf, bnum_t block, uint count) {
    return ERR_NOT_SUPPORTED;
}

static ssize_t bio_no_block_write(bdev_t *dev, const void *buf, bnum_t block, uint count) {
    return ERR_NOT_SUPPORTED;
}

void bio_initialize_bdev(bdev_t *dev, const char *name, size_t block_size, bnum_t block_count) {
    ASSERT(dev && name && block_size);
    memset(dev, 0, sizeof(*dev));
    list_clear_node(&dev->node);
    dev->name = strdup(name);
    ASSERT(dev->name);
    dev->block_size = block_size;
    dev->block_count = block_count;
    dev->total_size = (off_t)block_count * (off_t)block_size;
    dev->ref = 0;
    dev->read = bio_default_read;
    dev->write = bio_default_write;
    dev->read_block = bio_no_block_io;
    dev->write_block = bio_no_block_write;
}

void bio_register_device(bdev_t *dev) {
    mutex_acquire(&bdev_lock);
    dev->ref = 1; /* the registry's reference */
    list_add_tail(&bdevs, &dev->node);
    mutex_release(&bdev_lock);
}

static void bdev_dec_ref(bdev_t *dev) {
    if (__atomic_sub_fetch(&dev->ref, 1, __ATOMIC_SEQ_CST) == 0) {
        /* last reference gone: let the driver clean up */
        char *name = dev->name;
        if (dev->close)
            dev->close(dev);
        free(name);
    }
}

void bio_unregister_device(bdev_t *dev) {
    mutex_acquire(&bdev_lock);
    list_delete(&dev->node);
    mutex_release(&bdev_lock);
    bdev_dec_ref(dev);
}

bdev_t *bio_open(const char *name) {
    bdev_t *found = NULL, *dev;
    mutex_acquire(&bdev_lock);
    list_for_every_entry(&bdevs, dev, bdev_t, node) {
        if (!strcmp(dev->name, name)) {
            __atomic_add_fetch(&dev->ref, 1, __ATOMIC_SEQ_CST);
            found = dev;
            break;
        }
    }
    mutex_release(&bdev_lock);
    return found;
}

void bio_close(bdev_t *dev) {
    bdev_dec_ref(dev);
}

ssize_t bio_read(bdev_t *dev, void *buf, off_t offset, size_t len) {
    len = trim_range(dev, offset, len);
    return len ? dev->read(dev, buf, offset, len) : 0;
}

ssize_t bio_write(bdev_t *dev, const void *buf, off_t offset, size_t len) {
    len = trim_range(dev, offset, len);
    return len ? dev->write(dev, buf, offset, len) : 0;
}

ssize_t bio_read_block(bdev_t *dev, void *buf, bnum_t block, uint count) {
    if (block >= dev->block_count)
        return 0;
    if (count > dev->block_count - block)
        count = dev->block_count - block;
    return count ? dev->read_block(dev, buf, block, count) : 0;
}

ssize_t bio_write_block(bdev_t *dev, const void *buf, bnum_t block, uint count) {
    if (block >= dev->block_count)
        return 0;
    if (count > dev->block_count - block)
        count = dev->block_count - block;
    return count ? dev->write_block(dev, buf, block, count) : 0;
}

void bio_dump_devices(void) {
    bdev_t *dev;
    printf("block devices:\n");
    mutex_acquire(&bdev_lock);
    list_for_every_entry(&bdevs, dev, bdev_t, node) {
        printf("  %-10s size %10lld  block size %5lu  refs %d\n", dev->name, (long long)dev->total_size,
               (unsigned long)dev->block_size, dev->ref);
    }
    mutex_release(&bdev_lock);
}

static int cmd_bio(int argc, char **argv) {
    if (argc >= 2 && !strcmp(argv[1], "list")) {
        bio_dump_devices();
        return 0;
    }
    if (argc >= 4 && !strcmp(argv[1], "mem")) {
        return create_membdev(argv[2], NULL, strtoul(argv[3], NULL, 0));
    }
    if (argc >= 3 && !strcmp(argv[1], "dump")) {
        bdev_t *dev = bio_open(argv[2]);
        if (!dev) {
            printf("no such device\n");
            return ERR_NOT_FOUND;
        }
        off_t offset = (argc > 3) ? (off_t)strtoull(argv[3], NULL, 0) : 0;
        size_t len = (argc > 4) ? strtoul(argv[4], NULL, 0) : 64;
        uint8_t buf[64];
        while (len) {
            ssize_t n = bio_read(dev, buf, offset, MIN(len, sizeof(buf)));
            if (n <= 0)
                break;
            hexdump8(buf, (size_t)n);
            offset += n;
            len -= (size_t)n;
        }
        bio_close(dev);
        return 0;
    }
    printf("usage: bio list | bio mem <name> <bytes> | bio dump <dev> [offset] [len]\n");
    return ERR_INVALID_ARGS;
}
STATIC_COMMAND("bio", "block devices: list | mem <name> <bytes> | dump <dev> [off] [len]", cmd_bio)
