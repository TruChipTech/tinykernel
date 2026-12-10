/*
 * TinyKernel - memfs: a heap backed, hierarchical, read/write file system
 */
#include <lib/fs.h>
#include <kernel/mutex.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <tk/init.h>
#include <tk/list.h>
#include <stdlib.h>
#include <string.h>

struct memfs_node {
    struct list_node sibling;
    struct list_node children;
    struct memfs_node *parent;
    struct memfs *fs;
    bool is_dir;
    bool unlinked;      /* removed while open: freed on last close */
    int open_count;
    uint8_t *data;
    size_t len, cap;
    char name[FS_MAX_FILE_LEN];
};

struct memfs {
    mutex_t lock;
    struct memfs_node root;
};

struct memfs_dir {
    struct memfs_node *node;
    unsigned index;
};

static struct memfs_node *find_child(struct memfs_node *dir, const char *name, size_t len) {
    struct memfs_node *n;
    list_for_every_entry(&dir->children, n, struct memfs_node, sibling) {
        if (strlen(n->name) == len && !memcmp(n->name, name, len))
            return n;
    }
    return NULL;
}

/* walk 'path' (normalized, relative to the fs root).  lock held. */
static struct memfs_node *lookup(struct memfs *fs, const char *path) {
    struct memfs_node *n = &fs->root;
    while (*path) {
        size_t len = strcspn(path, "/");
        if (!n->is_dir)
            return NULL;
        n = find_child(n, path, len);
        if (!n)
            return NULL;
        path += len;
        while (*path == '/')
            path++;
    }
    return n;
}

/* split into parent directory node and leaf name.  lock held. */
static status_t lookup_parent(struct memfs *fs, const char *path, struct memfs_node **parent,
                              const char **leaf) {
    const char *slash = strrchr(path, '/');
    if (!*path)
        return ERR_BAD_PATH;
    if (!slash) {
        *parent = &fs->root;
        *leaf = path;
    } else {
        char dir[FS_MAX_PATH_LEN];
        size_t n = (size_t)(slash - path);
        memcpy(dir, path, n);
        dir[n] = 0;
        *parent = lookup(fs, dir);
        *leaf = slash + 1;
    }
    if (!*parent || !(*parent)->is_dir)
        return ERR_NOT_FOUND;
    if (!**leaf || strlen(*leaf) >= FS_MAX_FILE_LEN)
        return ERR_BAD_PATH;
    return NO_ERROR;
}

static struct memfs_node *new_node(struct memfs *fs, struct memfs_node *parent, const char *name, bool is_dir) {
    struct memfs_node *n = calloc(1, sizeof(*n));
    if (!n)
        return NULL;
    list_initialize(&n->children);
    n->parent = parent;
    n->fs = fs;
    n->is_dir = is_dir;
    strlcpy(n->name, name, sizeof(n->name));
    list_add_tail(&parent->children, &n->sibling);
    return n;
}

static void free_node(struct memfs_node *n) {
    free(n->data);
    free(n);
}

static status_t resize(struct memfs_node *n, size_t len) {
    if (len > n->cap) {
        size_t cap = n->cap ? n->cap : 64;
        while (cap < len)
            cap *= 2;
        uint8_t *p = realloc(n->data, cap);
        if (!p)
            return ERR_NO_MEMORY;
        n->data = p;
        n->cap = cap;
    }
    if (len > n->len)
        memset(n->data + n->len, 0, len - n->len);
    n->len = len;
    return NO_ERROR;
}

static status_t memfs_mount(struct bdev *dev, fscookie **cookie) {
    struct memfs *fs = calloc(1, sizeof(*fs));
    if (!fs)
        return ERR_NO_MEMORY;
    mutex_init(&fs->lock);
    list_initialize(&fs->root.children);
    fs->root.is_dir = true;
    fs->root.fs = fs;
    *cookie = (fscookie *)fs;
    return NO_ERROR;
}

static void free_tree(struct memfs_node *dir) {
    struct memfs_node *n, *tmp;
    list_for_every_entry_safe(&dir->children, n, tmp, struct memfs_node, sibling) {
        if (n->is_dir)
            free_tree(n);
        list_delete(&n->sibling);
        free_node(n);
    }
}

static status_t memfs_unmount(fscookie *cookie) {
    struct memfs *fs = (struct memfs *)cookie;
    free_tree(&fs->root);
    mutex_destroy(&fs->lock);
    free(fs);
    return NO_ERROR;
}

static status_t memfs_open(fscookie *cookie, const char *path, filecookie **fcookie) {
    struct memfs *fs = (struct memfs *)cookie;
    status_t err = NO_ERROR;

    mutex_acquire(&fs->lock);
    struct memfs_node *n = lookup(fs, path);
    if (!n)
        err = ERR_NOT_FOUND;
    else if (n->is_dir)
        err = ERR_NOT_FILE;
    else {
        n->open_count++;
        *fcookie = (filecookie *)n;
    }
    mutex_release(&fs->lock);
    return err;
}

static status_t memfs_create(fscookie *cookie, const char *path, filecookie **fcookie, uint64_t len) {
    struct memfs *fs = (struct memfs *)cookie;
    struct memfs_node *parent;
    const char *leaf;

    mutex_acquire(&fs->lock);
    status_t err = lookup_parent(fs, path, &parent, &leaf);
    if (err == NO_ERROR && find_child(parent, leaf, strlen(leaf)))
        err = ERR_ALREADY_EXISTS;
    if (err == NO_ERROR) {
        struct memfs_node *n = new_node(fs, parent, leaf, false);
        if (!n) {
            err = ERR_NO_MEMORY;
        } else if ((err = resize(n, (size_t)len)) < 0) {
            list_delete(&n->sibling);
            free_node(n);
        } else {
            n->open_count = 1;
            *fcookie = (filecookie *)n;
        }
    }
    mutex_release(&fs->lock);
    return err;
}

static status_t memfs_mkdir(fscookie *cookie, const char *path) {
    struct memfs *fs = (struct memfs *)cookie;
    struct memfs_node *parent;
    const char *leaf;

    mutex_acquire(&fs->lock);
    status_t err = lookup_parent(fs, path, &parent, &leaf);
    if (err == NO_ERROR && find_child(parent, leaf, strlen(leaf)))
        err = ERR_ALREADY_EXISTS;
    if (err == NO_ERROR && !new_node(fs, parent, leaf, true))
        err = ERR_NO_MEMORY;
    mutex_release(&fs->lock);
    return err;
}

static status_t memfs_remove(fscookie *cookie, const char *path) {
    struct memfs *fs = (struct memfs *)cookie;
    status_t err = NO_ERROR;

    mutex_acquire(&fs->lock);
    struct memfs_node *n = lookup(fs, path);
    if (!n || n == &fs->root) {
        err = n ? ERR_NOT_ALLOWED : ERR_NOT_FOUND;
    } else if (n->is_dir && (!list_is_empty(&n->children) || n->open_count)) {
        err = ERR_BUSY; /* directory not empty or being listed */
    } else {
        list_delete(&n->sibling);
        if (n->open_count)
            n->unlinked = true; /* still usable through open handles */
        else
            free_node(n);
    }
    mutex_release(&fs->lock);
    return err;
}

static status_t memfs_close(filecookie *fcookie) {
    struct memfs_node *n = (struct memfs_node *)fcookie;
    struct memfs *fs = n->fs;

    mutex_acquire(&fs->lock);
    if (--n->open_count == 0 && n->unlinked)
        free_node(n);
    mutex_release(&fs->lock);
    return NO_ERROR;
}

static status_t memfs_stat(filecookie *fcookie, struct file_stat *stat) {
    struct memfs_node *n = (struct memfs_node *)fcookie;
    mutex_acquire(&n->fs->lock);
    stat->is_dir = n->is_dir;
    stat->size = n->len;
    mutex_release(&n->fs->lock);
    return NO_ERROR;
}

static ssize_t memfs_read(filecookie *fcookie, void *buf, off_t offset, size_t len) {
    struct memfs_node *n = (struct memfs_node *)fcookie;
    ssize_t ret = 0;

    if (offset < 0)
        return ERR_INVALID_ARGS;
    mutex_acquire(&n->fs->lock);
    if ((uint64_t)offset < n->len) {
        if (len > n->len - (size_t)offset)
            len = n->len - (size_t)offset;
        memcpy(buf, n->data + offset, len);
        ret = (ssize_t)len;
    }
    mutex_release(&n->fs->lock);
    return ret;
}

static ssize_t memfs_write(filecookie *fcookie, const void *buf, off_t offset, size_t len) {
    struct memfs_node *n = (struct memfs_node *)fcookie;
    ssize_t ret;

    if (offset < 0 || (uint64_t)offset + len > (SIZE_MAX / 4))
        return ERR_INVALID_ARGS;
    mutex_acquire(&n->fs->lock);
    size_t end = (size_t)offset + len;
    status_t err = (end > n->len) ? resize(n, end) : NO_ERROR;
    if (err < 0) {
        ret = err;
    } else {
        memcpy(n->data + offset, buf, len);
        ret = (ssize_t)len;
    }
    mutex_release(&n->fs->lock);
    return ret;
}

static status_t memfs_truncate(filecookie *fcookie, uint64_t len) {
    struct memfs_node *n = (struct memfs_node *)fcookie;
    if (len > SIZE_MAX / 4)
        return ERR_TOO_BIG;
    mutex_acquire(&n->fs->lock);
    status_t err = resize(n, (size_t)len);
    mutex_release(&n->fs->lock);
    return err;
}

static status_t memfs_opendir(fscookie *cookie, const char *path, dircookie **dcookie) {
    struct memfs *fs = (struct memfs *)cookie;
    status_t err = NO_ERROR;

    struct memfs_dir *d = malloc(sizeof(*d));
    if (!d)
        return ERR_NO_MEMORY;
    mutex_acquire(&fs->lock);
    struct memfs_node *n = lookup(fs, path);
    if (!n)
        err = ERR_NOT_FOUND;
    else if (!n->is_dir)
        err = ERR_NOT_DIR;
    else {
        n->open_count++; /* pins the directory */
        d->node = n;
        d->index = 0;
        *dcookie = (dircookie *)d;
    }
    mutex_release(&fs->lock);
    if (err < 0)
        free(d);
    return err;
}

static status_t memfs_readdir(dircookie *dcookie, struct dirent *ent) {
    struct memfs_dir *d = (struct memfs_dir *)dcookie;
    status_t err = ERR_NOT_FOUND;
    unsigned i = 0;
    struct memfs_node *n;

    mutex_acquire(&d->node->fs->lock);
    list_for_every_entry(&d->node->children, n, struct memfs_node, sibling) {
        if (i++ == d->index) {
            strlcpy(ent->name, n->name, sizeof(ent->name));
            d->index++;
            err = NO_ERROR;
            break;
        }
    }
    mutex_release(&d->node->fs->lock);
    return err;
}

static status_t memfs_closedir(dircookie *dcookie) {
    struct memfs_dir *d = (struct memfs_dir *)dcookie;
    mutex_acquire(&d->node->fs->lock);
    d->node->open_count--;
    mutex_release(&d->node->fs->lock);
    free(d);
    return NO_ERROR;
}

static const struct fs_api memfs_api = {
    .mount = memfs_mount,
    .unmount = memfs_unmount,
    .open = memfs_open,
    .create = memfs_create,
    .remove = memfs_remove,
    .truncate = memfs_truncate,
    .stat = memfs_stat,
    .read = memfs_read,
    .write = memfs_write,
    .close = memfs_close,
    .mkdir = memfs_mkdir,
    .opendir = memfs_opendir,
    .readdir = memfs_readdir,
    .closedir = memfs_closedir,
};

static void memfs_init(uint level) {
    fs_register_type("memfs", &memfs_api, 0);
#ifndef FS_NO_AUTOMOUNT
    /* a writable root file system out of the box */
    fs_mount("/", "memfs", NULL);
#endif
}
TK_INIT_HOOK(memfs, memfs_init, TK_INIT_LEVEL_THREADING);

#if WITH_LIB_UNITTEST
#include <lib/unittest.h>
#include <lib/heap.h>

TEST(fs, path_normalize) {
    static const struct {
        const char *in, *out;
    } cases[] = {
        { "/", "/" },           { "//a///b/", "/a/b" },   { "/a/./b", "/a/b" }, { "/a/../b", "/b" },
        { "/a/b/..", "/a" },    { "/..", "/" },           { "/a/b/../../c", "/c" }, { "/a/..", "/" },
    };
    for (size_t i = 0; i < countof(cases); i++) {
        char buf[FS_MAX_PATH_LEN];
        strlcpy(buf, cases[i].in, sizeof(buf));
        fs_normalize_path(buf);
        if (strcmp(buf, cases[i].out)) {
            printf("    normalize(\"%s\") = \"%s\", want \"%s\"\n", cases[i].in, buf, cases[i].out);
            EXPECT_TRUE(!"path mismatch");
        }
    }
}

TEST(fs, memfs) {
    struct heap_stats before, after;
    filehandle *f, *f2;
    dirhandle *d;
    struct dirent ent;
    struct file_stat st;
    char buf[64];

    heap_get_stats(&before);
    ASSERT_EQ(fs_mount("/fstest", "memfs", NULL), NO_ERROR);
    EXPECT_EQ(fs_mount("/fstest", "memfs", NULL), ERR_ALREADY_MOUNTED);
    EXPECT_EQ(fs_mount("/other", "nosuchfs", NULL), ERR_NOT_FOUND);

    /* create, write, read back */
    EXPECT_EQ(fs_open_file("/fstest/hello.txt", &f), ERR_NOT_FOUND);
    ASSERT_EQ(fs_create_file("/fstest/hello.txt", &f, 0), NO_ERROR);
    EXPECT_EQ(fs_create_file("/fstest/hello.txt", &f2, 0), ERR_ALREADY_EXISTS);
    EXPECT_EQ(fs_write_file(f, "hello world", 0, 11), 11);
    EXPECT_EQ(fs_write_file(f, "TINY", 6, 4), 4);
    EXPECT_EQ(fs_stat_file(f, &st), NO_ERROR);
    EXPECT_EQ(st.size, 11);
    EXPECT_FALSE(st.is_dir);
    memset(buf, 0, sizeof(buf));
    EXPECT_EQ(fs_read_file(f, buf, 0, sizeof(buf)), 11);
    EXPECT_EQ(strcmp(buf, "hello TINYd"), 0);
    EXPECT_EQ(fs_read_file(f, buf, 6, 4), 4);
    EXPECT_EQ(fs_read_file(f, buf, 100, 4), 0);
    /* sparse write zero fills the gap */
    EXPECT_EQ(fs_write_file(f, "!", 500, 1), 1);
    EXPECT_EQ(fs_read_file(f, buf, 499, 2), 2);
    EXPECT_EQ(buf[0], 0);
    EXPECT_EQ(buf[1], '!');
    EXPECT_EQ(fs_truncate_file(f, 5), NO_ERROR);
    EXPECT_EQ(fs_read_file(f, buf, 0, sizeof(buf)), 5);
    EXPECT_EQ(fs_close_file(f), NO_ERROR);

    /* directories */
    EXPECT_EQ(fs_make_dir("/fstest/dir"), NO_ERROR);
    EXPECT_EQ(fs_make_dir("/fstest/dir"), ERR_ALREADY_EXISTS);
    EXPECT_EQ(fs_make_dir("/fstest/missing/sub"), ERR_NOT_FOUND);
    EXPECT_EQ(fs_make_dir("/fstest/dir/sub"), NO_ERROR);
    ASSERT_EQ(fs_create_file("/fstest/dir/../dir/./a.bin", &f, 16), NO_ERROR);
    EXPECT_EQ(fs_close_file(f), NO_ERROR);
    EXPECT_EQ(fs_open_file("/fstest/dir", &f), ERR_NOT_FILE);
    EXPECT_EQ(fs_open_dir("/fstest/hello.txt", &d), ERR_NOT_DIR);

    ASSERT_EQ(fs_open_dir("/fstest/dir", &d), NO_ERROR);
    int seen = 0;
    while (fs_read_dir(d, &ent) == NO_ERROR) {
        EXPECT_TRUE(!strcmp(ent.name, "sub") || !strcmp(ent.name, "a.bin"));
        seen++;
    }
    EXPECT_EQ(seen, 2);
    EXPECT_EQ(fs_unmount("/fstest"), ERR_BUSY); /* directory handle still open */
    EXPECT_EQ(fs_close_dir(d), NO_ERROR);

    /* removal */
    EXPECT_EQ(fs_remove_file("/fstest/dir"), ERR_BUSY); /* not empty */
    EXPECT_EQ(fs_remove_file("/fstest/dir/sub"), NO_ERROR);
    /* a removed file stays usable through an open handle */
    ASSERT_EQ(fs_open_file("/fstest/dir/a.bin", &f), NO_ERROR);
    EXPECT_EQ(fs_remove_file("/fstest/dir/a.bin"), NO_ERROR);
    EXPECT_EQ(fs_open_file("/fstest/dir/a.bin", &f2), ERR_NOT_FOUND);
    EXPECT_EQ(fs_read_file(f, buf, 0, sizeof(buf)), 16);
    EXPECT_EQ(fs_close_file(f), NO_ERROR);
    EXPECT_EQ(fs_remove_file("/fstest/dir"), NO_ERROR);
    EXPECT_EQ(fs_remove_file("/fstest/dir"), ERR_NOT_FOUND);

    EXPECT_EQ(fs_load_file("/fstest/hello.txt", buf, sizeof(buf)), 5);
    /* unmount releases everything that is left (hello.txt) */
    EXPECT_EQ(fs_unmount("/fstest"), NO_ERROR);
    EXPECT_EQ(fs_open_file("/fstest/hello.txt", &f), ERR_NOT_FOUND);
    heap_get_stats(&after);
    EXPECT_EQ(before.used, after.used);
}
#endif
