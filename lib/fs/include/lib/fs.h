/* TinyKernel - virtual file system layer */
#pragma once

#include <tk/types.h>

#define FS_MAX_PATH_LEN 128
#define FS_MAX_FILE_LEN 48

struct file_stat {
    bool is_dir;
    uint64_t size;
};

struct dirent {
    char name[FS_MAX_FILE_LEN];
};

typedef struct filehandle filehandle;
typedef struct dirhandle dirhandle;

/* ---- user API: all paths are absolute ("/a/b"); "." and ".." are resolved ---- */
status_t fs_mount(const char *path, const char *fsname, const char *device);
status_t fs_unmount(const char *path);

status_t fs_create_file(const char *path, filehandle **handle, uint64_t len);
status_t fs_open_file(const char *path, filehandle **handle);
ssize_t fs_read_file(filehandle *handle, void *buf, off_t offset, size_t len);
ssize_t fs_write_file(filehandle *handle, const void *buf, off_t offset, size_t len);
status_t fs_truncate_file(filehandle *handle, uint64_t len);
status_t fs_stat_file(filehandle *handle, struct file_stat *stat);
status_t fs_close_file(filehandle *handle);

status_t fs_make_dir(const char *path);
status_t fs_remove_file(const char *path);
status_t fs_open_dir(const char *path, dirhandle **handle);
status_t fs_read_dir(dirhandle *handle, struct dirent *ent);  /* ERR_NOT_FOUND at the end */
status_t fs_close_dir(dirhandle *handle);

/* read a whole file into ptr (at most maxlen bytes); returns bytes read */
ssize_t fs_load_file(const char *path, void *ptr, size_t maxlen);
/* clean up a path in place */
void fs_normalize_path(char *path);

/* ---- file system driver API ---- */
struct bdev;
typedef struct fscookie fscookie;
typedef struct filecookie filecookie;
typedef struct dircookie dircookie;

struct fs_api {
    status_t (*mount)(struct bdev *dev, fscookie **cookie);
    status_t (*unmount)(fscookie *cookie);
    status_t (*open)(fscookie *cookie, const char *path, filecookie **fcookie);
    status_t (*create)(fscookie *cookie, const char *path, filecookie **fcookie, uint64_t len);
    status_t (*remove)(fscookie *cookie, const char *path);
    status_t (*truncate)(filecookie *fcookie, uint64_t len);
    status_t (*stat)(filecookie *fcookie, struct file_stat *stat);
    ssize_t (*read)(filecookie *fcookie, void *buf, off_t offset, size_t len);
    ssize_t (*write)(filecookie *fcookie, const void *buf, off_t offset, size_t len);
    status_t (*close)(filecookie *fcookie);
    status_t (*mkdir)(fscookie *cookie, const char *path);
    status_t (*opendir)(fscookie *cookie, const char *path, dircookie **dcookie);
    status_t (*readdir)(dircookie *dcookie, struct dirent *ent);
    status_t (*closedir)(dircookie *dcookie);
};

#define FS_FLAG_NEEDS_DEVICE 1

status_t fs_register_type(const char *name, const struct fs_api *api, unsigned flags);
