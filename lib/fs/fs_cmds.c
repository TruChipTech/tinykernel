/* TinyKernel - file system shell commands */
#include <lib/fs.h>
#include <tk/console_cmd.h>
#include <tk/err.h>
#include <stdio.h>
#include <string.h>

static int report(status_t err) {
    if (err < 0)
        printf("error %d (%s)\n", err, tk_strerror(err));
    return err;
}

static int cmd_ls(int argc, char **argv) {
    const char *path = (argc > 1) ? argv[1] : "/";
    dirhandle *d;
    struct dirent ent;

    status_t err = fs_open_dir(path, &d);
    if (err < 0)
        return report(err);
    while (fs_read_dir(d, &ent) == NO_ERROR) {
        char full[FS_MAX_PATH_LEN];
        filehandle *f;
        struct file_stat st;
        snprintf(full, sizeof(full), "%s/%s", path, ent.name);
        if (fs_open_file(full, &f) == NO_ERROR) {
            fs_stat_file(f, &st);
            fs_close_file(f);
            printf("%10llu  %s\n", (unsigned long long)st.size, ent.name);
        } else {
            printf("     <dir>  %s/\n", ent.name);
        }
    }
    fs_close_dir(d);
    return 0;
}

static int cmd_cat(int argc, char **argv) {
    if (argc < 2) {
        printf("usage: cat <file>\n");
        return ERR_INVALID_ARGS;
    }
    filehandle *f;
    status_t err = fs_open_file(argv[1], &f);
    if (err < 0)
        return report(err);
    char buf[65];
    off_t off = 0;
    ssize_t n;
    while ((n = fs_read_file(f, buf, off, sizeof(buf) - 1)) > 0) {
        buf[n] = 0;
        printf("%s", buf);
        off += n;
    }
    printf("\n");
    fs_close_file(f);
    return 0;
}

static int cmd_write(int argc, char **argv) {
    if (argc < 3) {
        printf("usage: write <file> <text...>   (creates or replaces the file)\n");
        return ERR_INVALID_ARGS;
    }
    filehandle *f;
    status_t err = fs_create_file(argv[1], &f, 0);
    if (err == ERR_ALREADY_EXISTS) {
        err = fs_open_file(argv[1], &f);
        if (err == NO_ERROR)
            fs_truncate_file(f, 0);
    }
    if (err < 0)
        return report(err);
    off_t off = 0;
    for (int i = 2; i < argc; i++) {
        ssize_t n = fs_write_file(f, argv[i], off, strlen(argv[i]));
        if (n < 0) {
            fs_close_file(f);
            return report((status_t)n);
        }
        off += n;
        if (i + 1 < argc) {
            fs_write_file(f, " ", off, 1);
            off++;
        }
    }
    fs_close_file(f);
    return 0;
}

static int cmd_mkdir(int argc, char **argv) {
    if (argc < 2) {
        printf("usage: mkdir <path>\n");
        return ERR_INVALID_ARGS;
    }
    return report(fs_make_dir(argv[1]));
}

static int cmd_rm(int argc, char **argv) {
    if (argc < 2) {
        printf("usage: rm <path>\n");
        return ERR_INVALID_ARGS;
    }
    return report(fs_remove_file(argv[1]));
}

static int cmd_mount(int argc, char **argv) {
    if (argc < 3) {
        printf("usage: mount <path> <fstype> [device]\n");
        return ERR_INVALID_ARGS;
    }
    return report(fs_mount(argv[1], argv[2], argc > 3 ? argv[3] : NULL));
}

static int cmd_umount(int argc, char **argv) {
    if (argc < 2) {
        printf("usage: umount <path>\n");
        return ERR_INVALID_ARGS;
    }
    return report(fs_unmount(argv[1]));
}

STATIC_COMMAND("ls", "ls [path]: list a directory", cmd_ls)
STATIC_COMMAND("cat", "cat <file>: print a file", cmd_cat)
STATIC_COMMAND("write", "write <file> <text...>: create/replace a file", cmd_write)
STATIC_COMMAND("mkdir", "mkdir <path>", cmd_mkdir)
STATIC_COMMAND("rm", "rm <path>: remove a file or empty directory", cmd_rm)
STATIC_COMMAND("mount", "mount <path> <fstype> [device]", cmd_mount)
STATIC_COMMAND("umount", "umount <path>", cmd_umount)
