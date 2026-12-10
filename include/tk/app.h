/* TinyKernel - statically registered applications */
#pragma once

#include <tk/compiler.h>
#include <tk/types.h>

struct app_descriptor;
typedef void (*app_init)(const struct app_descriptor *);
typedef void (*app_entry)(const struct app_descriptor *, void *args);

#define APP_FLAG_NO_AUTOSTART 0x1

struct app_descriptor {
    const char *name;
    app_init init;      /* called in the init thread, may be NULL */
    app_entry entry;    /* run in its own thread, may be NULL */
    unsigned int flags;
    size_t stack_size;  /* 0 = default */
    int priority;       /* 0 = default */
};

#define APP_START(appname) \
    static const struct app_descriptor _app_##appname \
        __USED __ALIGNED(sizeof(void *)) __SECTION("tk_apps") = { .name = #appname,
#define APP_END };

void apps_init(void);
status_t app_start_by_name(const char *name);
