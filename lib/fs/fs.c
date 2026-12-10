/* TinyKernel - virtual file system layer */
#include <lib/fs.h>
#include <lib/bio.h>
#include <kernel/mutex.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <tk/list.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_FS_TYPES 4

static struct {
    const char *name;
    const struct fs_api *api;
    unsigned flags;
} fs_types[MAX_FS_TYPES];

struct fs_mount {
    struct list_node node;
    char path[FS_MAX_PATH_LEN];
    size_t pathlen;
    bdev_t *dev;
    fscookie *cookie;
    const struct fs_api *api;
    int ref;   /* open files + dirs + 1 for being mounted */
};

struct filehandle {
    filecookie *cookie;
    struct fs_mount *mount;
};

struct dirhandle {
    dircookie *cookie;
    struct fs_mount *mount;
};

static struct list_node mounts = LIST_INITIAL_VALUE(mounts);
static mutex_t mount_lock = MUTEX_INITIAL_VALUE(mount_lock);

status_t fs_register_type(const char *name, const struct fs_api *api, unsigned flags) {
    for (int i = 0; i < MAX_FS_TYPES; i++) {
        if (!fs_types[i].name) {
            fs_types[i].name = name;
            fs_types[i].api = api;
            fs_types[i].flags = flags;
            return NO_ERROR;
        }
    }
    return ERR_NO_RESOURCES;
}

void fs_normalize_path(char *path) {
    /* in place: output never gets ahead of input */
    size_t out = 0;
    const char *in = path;
    bool absolute = (*in == '/');

    if (absolute)
        path[out++] = '/';
    while (*in) {
        while (*in == '/')
            in++;
        if (!*in)
            break;
        size_t len = strcspn(in, "/");
        if (len == 1 && in[0] == '.') {
            /* skip */
        } else if (len == 2 && in[0] == '.' && in[1] == '.') {
            /* drop the previous component */
            if (out > (absolute ? 1u : 0u)) {
                out--; /* trailing separator or last char */
                while (out > (absolute ? 1u : 0u) && path[out - 1] != '/')
                    out--;
                if (out > 1 && path[out - 1] == '/')
                    out--;
            }
        } else {
            if (out > 0 && path[out - 1] != '/')
                path[out++] = '/';
            memmove(path + out, in, len);
            out += len;
        }
        in += len;
    }
    path[out] = 0;
}

/* longest mount whose path is a prefix of 'path'.  takes a reference. */
static struct fs_mount *find_mount(const char *path, const char **remainder) {
    struct fs_mount *best = NULL, *m;

    mutex_acquire(&mount_lock);
    list_for_every_entry(&mounts, m, struct fs_mount, node) {
        bool match;
        if (m->pathlen == 1)
            match = true; /* "/" */
        else
            match = !strncmp(path, m->path, m->pathlen) && (path[m->pathlen] == '/' || path[m->pathlen] == 0);
        if (match && (!best || m->pathlen > best->pathlen))
            best = m;
    }
    if (best) {
        best->ref++;
        const char *rest = path + (best->pathlen == 1 ? 0 : best->pathlen);
        while (*rest == '/')
            rest++;
        *remainder = rest;
    }
    mutex_release(&mount_lock);
    return best;
}

static void put_mount(struct fs_mount *m) {
    mutex_acquire(&mount_lock);
    m->ref--;
    mutex_release(&mount_lock);
}

static status_t prepare_path(const char *path, char *out) {
    if (!path || path[0] != '/')
        return ERR_BAD_PATH;
    if (strlcpy(out, path, FS_MAX_PATH_LEN) >= FS_MAX_PATH_LEN)
        return ERR_BAD_PATH;
    fs_normalize_path(out);
    return NO_ERROR;
}

status_t fs_mount(const char *path, const char *fsname, const char *device) {
    char temp[FS_MAX_PATH_LEN];
    const struct fs_api *api = NULL;
    unsigned flags = 0;

    status_t err = prepare_path(path, temp);
    if (err < 0)
        return err;
    for (int i = 0; i < MAX_FS_TYPES; i++) {
        if (fs_types[i].name && !strcmp(fs_types[i].name, fsname)) {
            api = fs_types[i].api;
            flags = fs_types[i].flags;
        }
    }
    if (!api)
        return ERR_NOT_FOUND;

    mutex_acquire(&mount_lock);
    struct fs_mount *m;
    list_for_every_entry(&mounts, m, struct fs_mount, node) {
        if (!strcmp(m->path, temp)) {
            mutex_release(&mount_lock);
            return ERR_ALREADY_MOUNTED;
        }
    }
    mutex_release(&mount_lock);

    bdev_t *dev = NULL;
    if (device && *device) {
        dev = bio_open(device);
        if (!dev)
            return ERR_NOT_FOUND;
    } else if (flags & FS_FLAG_NEEDS_DEVICE) {
        return ERR_INVALID_ARGS;
    }

    m = calloc(1, sizeof(*m));
    if (!m) {
        err = ERR_NO_MEMORY;
        goto fail;
    }
    err = api->mount(dev, &m->cookie);
    if (err < 0)
        goto fail;
    strlcpy(m->path, temp, sizeof(m->path));
    m->pathlen = strlen(m->path);
    m->dev = dev;
    m->api = api;
    m->ref = 1;
    mutex_acquire(&mount_lock);
    list_add_head(&mounts, &m->node);
    mutex_release(&mount_lock);
    return NO_ERROR;

fail:
    free(m);
    if (dev)
        bio_close(dev);
    return err;
}

status_t fs_unmount(const char *path) {
    char temp[FS_MAX_PATH_LEN];
    status_t err = prepare_path(path, temp);
    if (err < 0)
        return err;

    mutex_acquire(&mount_lock);
    struct fs_mount *m, *found = NULL;
    list_for_every_entry(&mounts, m, struct fs_mount, node) {
        if (!strcmp(m->path, temp)) {
            found = m;
            break;
        }
    }
    if (!found) {
        mutex_release(&mount_lock);
        return ERR_NOT_FOUND;
    }
    if (found->ref > 1) {
        mutex_release(&mount_lock);
        return ERR_BUSY; /* open files or directories */
    }
    list_delete(&found->node);
    mutex_release(&mount_lock);

    err = found->api->unmount(found->cookie);
    if (found->dev)
        bio_close(found->dev);
    free(found);
    return err;
}

static status_t open_common(const char *path, filehandle **handle, bool create, uint64_t len) {
    char temp[FS_MAX_PATH_LEN];
    const char *rest;

    status_t err = prepare_path(path, temp);
    if (err < 0)
        return err;
    struct fs_mount *m = find_mount(temp, &rest);
    if (!m)
        return ERR_NOT_FOUND;

    filehandle *f = malloc(sizeof(*f));
    if (!f) {
        put_mount(m);
        return ERR_NO_MEMORY;
    }
    if (create)
        err = m->api->create ? m->api->create(m->cookie, rest, &f->cookie, len) : ERR_NOT_SUPPORTED;
    else
        err = m->api->open(m->cookie, rest, &f->cookie);
    if (err < 0) {
        free(f);
        put_mount(m);
        return err;
    }
    f->mount = m;
    *handle = f;
    return NO_ERROR;
}

status_t fs_open_file(const char *path, filehandle **handle) {
    return open_common(path, handle, false, 0);
}

status_t fs_create_file(const char *path, filehandle **handle, uint64_t len) {
    return open_common(path, handle, true, len);
}

ssize_t fs_read_file(filehandle *handle, void *buf, off_t offset, size_t len) {
    return handle->mount->api->read(handle->cookie, buf, offset, len);
}

ssize_t fs_write_file(filehandle *handle, const void *buf, off_t offset, size_t len) {
    if (!handle->mount->api->write)
        return ERR_NOT_SUPPORTED;
    return handle->mount->api->write(handle->cookie, buf, offset, len);
}

status_t fs_truncate_file(filehandle *handle, uint64_t len) {
    if (!handle->mount->api->truncate)
        return ERR_NOT_SUPPORTED;
    return handle->mount->api->truncate(handle->cookie, len);
}

status_t fs_stat_file(filehandle *handle, struct file_stat *stat) {
    return handle->mount->api->stat(handle->cookie, stat);
}

status_t fs_close_file(filehandle *handle) {
    status_t err = handle->mount->api->close(handle->cookie);
    put_mount(handle->mount);
    free(handle);
    return err;
}

static status_t path_op(const char *path, bool is_mkdir) {
    char temp[FS_MAX_PATH_LEN];
    const char *rest;

    status_t err = prepare_path(path, temp);
    if (err < 0)
        return err;
    struct fs_mount *m = find_mount(temp, &rest);
    if (!m)
        return ERR_NOT_FOUND;
    if (is_mkdir)
        err = m->api->mkdir ? m->api->mkdir(m->cookie, rest) : ERR_NOT_SUPPORTED;
    else
        err = m->api->remove ? m->api->remove(m->cookie, rest) : ERR_NOT_SUPPORTED;
    put_mount(m);
    return err;
}

status_t fs_make_dir(const char *path) {
    return path_op(path, true);
}

status_t fs_remove_file(const char *path) {
    return path_op(path, false);
}

status_t fs_open_dir(const char *path, dirhandle **handle) {
    char temp[FS_MAX_PATH_LEN];
    const char *rest;

    status_t err = prepare_path(path, temp);
    if (err < 0)
        return err;
    struct fs_mount *m = find_mount(temp, &rest);
    if (!m)
        return ERR_NOT_FOUND;
    dirhandle *d = malloc(sizeof(*d));
    if (!d) {
        put_mount(m);
        return ERR_NO_MEMORY;
    }
    err = m->api->opendir ? m->api->opendir(m->cookie, rest, &d->cookie) : ERR_NOT_SUPPORTED;
    if (err < 0) {
        free(d);
        put_mount(m);
        return err;
    }
    d->mount = m;
    *handle = d;
    return NO_ERROR;
}

status_t fs_read_dir(dirhandle *handle, struct dirent *ent) {
    return handle->mount->api->readdir(handle->cookie, ent);
}

status_t fs_close_dir(dirhandle *handle) {
    status_t err = handle->mount->api->closedir(handle->cookie);
    put_mount(handle->mount);
    free(handle);
    return err;
}

ssize_t fs_load_file(const char *path, void *ptr, size_t maxlen) {
    filehandle *f;
    status_t err = fs_open_file(path, &f);
    if (err < 0)
        return err;
    ssize_t n = fs_read_file(f, ptr, 0, maxlen);
    fs_close_file(f);
    return n;
}
