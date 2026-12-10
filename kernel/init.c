/* TinyKernel - init hooks and applications */
#include <tk/init.h>
#include <tk/app.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <kernel/thread.h>
#include <string.h>

extern const struct tk_init_struct __start_tk_init[];
extern const struct tk_init_struct __stop_tk_init[];
extern const struct app_descriptor __start_tk_apps[];
extern const struct app_descriptor __stop_tk_apps[];

void tk_init_level(uint start_level, uint stop_level) {
    uint last = start_level ? start_level - 1 : 0;
    bool first = (start_level == 0);

    for (;;) {
        /* find the lowest level above 'last' */
        const struct tk_init_struct *found = NULL;
        for (const struct tk_init_struct *p = __start_tk_init; p != __stop_tk_init; p++) {
            if ((p->level > last || (first && p->level == 0)) && p->level <= stop_level &&
                (!found || p->level < found->level))
                found = p;
        }
        if (!found)
            break;
        /* run every hook registered at that level, in link order */
        uint level = found->level;
        for (const struct tk_init_struct *p = __start_tk_init; p != __stop_tk_init; p++) {
            if (p->level == level) {
                dprintf(SPEW, "init: %s (level %#x)\n", p->name, p->level);
                p->hook(p->level);
            }
        }
        last = level;
        first = false;
    }
}

static int app_thread_entry(void *arg) {
    const struct app_descriptor *app = arg;
    app->entry(app, NULL);
    return 0;
}

static status_t start_app(const struct app_descriptor *app) {
    thread_t *t = thread_create(app->name, app_thread_entry, (void *)app,
                                app->priority ? app->priority : DEFAULT_PRIORITY, app->stack_size);
    if (!t) {
        printf("failed to start app '%s': out of memory\n", app->name);
        return ERR_NO_MEMORY;
    }
    return thread_detach_and_resume(t);
}

void apps_init(void) {
    for (const struct app_descriptor *app = __start_tk_apps; app != __stop_tk_apps; app++) {
        if (app->init)
            app->init(app);
    }
    for (const struct app_descriptor *app = __start_tk_apps; app != __stop_tk_apps; app++) {
        if (app->entry && !(app->flags & APP_FLAG_NO_AUTOSTART))
            start_app(app);
    }
}

status_t app_start_by_name(const char *name) {
    for (const struct app_descriptor *app = __start_tk_apps; app != __stop_tk_apps; app++) {
        if (!strcmp(app->name, name) && app->entry)
            return start_app(app);
    }
    return ERR_NOT_FOUND;
}
