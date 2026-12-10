/* TinyKernel - shell command registration */
#pragma once

#include <tk/compiler.h>
#include <tk/types.h>

typedef int (*console_cmd_func)(int argc, char **argv);

struct console_cmd {
    const char *name;
    const char *help;
    console_cmd_func func;
};

/* Commands compile to nothing when the console is not part of the build. */
#if WITH_LIB_CONSOLE
#define STATIC_COMMAND(_name, _help, _func) \
    static const struct console_cmd _cmd_##_func \
        __USED __ALIGNED(sizeof(void *)) __SECTION("tk_commands") = { \
        .name = (_name), .help = (_help), .func = (_func) };
#else
#define STATIC_COMMAND(_name, _help, _func) \
    static const console_cmd_func _cmd_unused_##_func __UNUSED = (_func);
#endif

/* run one command line; returns the command's return value */
int console_run_line(char *line);
/* interactive read-eval loop, never returns */
void console_start(void);
