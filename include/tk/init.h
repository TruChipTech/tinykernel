/* TinyKernel - init hooks, run in level order during boot */
#pragma once

#include <tk/compiler.h>
#include <tk/types.h>

enum tk_init_level {
    TK_INIT_LEVEL_EARLIEST = 1,
    TK_INIT_LEVEL_HEAP     = 0x10000, /* heap is up */
    TK_INIT_LEVEL_KERNEL   = 0x20000, /* timers + scheduler are up */
    TK_INIT_LEVEL_THREADING= 0x30000, /* running in the init thread */
    TK_INIT_LEVEL_ARCH     = 0x40000,
    TK_INIT_LEVEL_PLATFORM = 0x50000,
    TK_INIT_LEVEL_TARGET   = 0x60000,
    TK_INIT_LEVEL_APPS     = 0x70000,
    TK_INIT_LEVEL_LAST     = 0x7fffffff,
};

typedef void (*tk_init_hook)(uint level);

struct tk_init_struct {
    uint level;
    tk_init_hook hook;
    const char *name;
};

#define TK_INIT_HOOK(_name, _hook, _level) \
    static const struct tk_init_struct _init_struct_##_name \
        __USED __ALIGNED(sizeof(void *)) __SECTION("tk_init") = { \
        .level = (_level), .hook = (_hook), .name = #_name, }

/* run all hooks with start_level <= level <= stop_level, in level order */
void tk_init_level(uint start_level, uint stop_level);
