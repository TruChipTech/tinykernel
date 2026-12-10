/*
 * TinyKernel - command shell
 *
 * Line editing (backspace, ^U, ^C), a small command history (up/down
 * arrows), "cmd1 ; cmd2" sequencing and quoted arguments.
 */
#include <tk/console_cmd.h>
#include <tk/debug.h>
#include <tk/err.h>
#include <lib/io.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#ifndef CONSOLE_LINE_LEN
#define CONSOLE_LINE_LEN 128
#endif
#ifndef CONSOLE_HISTORY
#define CONSOLE_HISTORY 8
#endif
#define MAX_ARGS 16

static void fputs_raw(const char *s) {
    console_write(s, strlen(s));
}

extern const struct console_cmd __start_tk_commands[];
extern const struct console_cmd __stop_tk_commands[];

static const struct console_cmd *find_command(const char *name) {
    for (const struct console_cmd *c = __start_tk_commands; c != __stop_tk_commands; c++) {
        if (!strcmp(c->name, name))
            return c;
    }
    return NULL;
}

/* split in place; handles "double quotes".  returns argc, or -1 on error */
static int tokenize(char *line, char **argv, int max) {
    int argc = 0;
    char *p = line;
    for (;;) {
        while (isspace((unsigned char)*p))
            p++;
        if (!*p)
            break;
        if (argc == max)
            return -1;
        if (*p == '"') {
            argv[argc++] = ++p;
            while (*p && *p != '"')
                p++;
            if (!*p)
                return -1;
            *p++ = 0;
        } else {
            argv[argc++] = p;
            while (*p && !isspace((unsigned char)*p))
                p++;
            if (*p)
                *p++ = 0;
        }
    }
    return argc;
}

static int run_one(char *line) {
    char *argv[MAX_ARGS];
    int argc = tokenize(line, argv, MAX_ARGS);
    if (argc < 0) {
        printf("syntax error\n");
        return ERR_INVALID_ARGS;
    }
    if (argc == 0)
        return 0;
    const struct console_cmd *cmd = find_command(argv[0]);
    if (!cmd) {
        printf("unknown command '%s' (try 'help')\n", argv[0]);
        return ERR_NOT_FOUND;
    }
    return cmd->func(argc, argv);
}

int console_run_line(char *line) {
    int ret = 0;
    /* commands separated by ';' (not inside quotes) */
    char *start = line;
    bool quoted = false;
    for (char *p = line;; p++) {
        if (*p == '"')
            quoted = !quoted;
        if ((*p == ';' && !quoted) || !*p) {
            bool last = !*p;
            *p = 0;
            ret = run_one(start);
            if (last)
                break;
            start = p + 1;
        }
    }
    return ret;
}

#if CONSOLE_HISTORY > 0
static char history[CONSOLE_HISTORY][CONSOLE_LINE_LEN];
static unsigned history_next, history_count;

static void history_add(const char *line) {
    if (!*line)
        return;
    unsigned last = (history_next + CONSOLE_HISTORY - 1) % CONSOLE_HISTORY;
    if (history_count && !strcmp(history[last], line))
        return;
    strlcpy(history[history_next], line, CONSOLE_LINE_LEN);
    history_next = (history_next + 1) % CONSOLE_HISTORY;
    if (history_count < CONSOLE_HISTORY)
        history_count++;
}

/* n = 1 is the most recent entry */
static const char *history_get(unsigned n) {
    if (n == 0 || n > history_count)
        return NULL;
    return history[(history_next + CONSOLE_HISTORY - n) % CONSOLE_HISTORY];
}
#endif

static void replace_line(char *buf, size_t *pos, const char *text) {
    while (*pos) {
        fputs_raw("\b \b");
        (*pos)--;
    }
    strlcpy(buf, text, CONSOLE_LINE_LEN);
    *pos = strlen(buf);
    fputs_raw(buf);
}

static void read_line(char *buf) {
    size_t pos = 0;
    unsigned hist = 0;
    int esc = 0;

    for (;;) {
        int c = getchar();
        if (c == EOF)
            continue;
        if (esc == 1) {
            esc = (c == '[') ? 2 : 0;
            continue;
        }
        if (esc == 2) {
            esc = 0;
#if CONSOLE_HISTORY > 0
            if (c == 'A') { /* up */
                const char *h = history_get(hist + 1);
                if (h) {
                    hist++;
                    replace_line(buf, &pos, h);
                }
            } else if (c == 'B') { /* down */
                if (hist > 1) {
                    hist--;
                    replace_line(buf, &pos, history_get(hist));
                } else {
                    hist = 0;
                    replace_line(buf, &pos, "");
                }
            }
#else
            (void)hist;
#endif
            continue;
        }
        switch (c) {
            case '\r':
            case '\n':
                putchar('\n');
                buf[pos] = 0;
                return;
            case 0x1b:
                esc = 1;
                break;
            case 0x08:
            case 0x7f:
                if (pos) {
                    pos--;
                    fputs_raw("\b \b");
                }
                break;
            case 0x15: /* ^U */
                replace_line(buf, &pos, "");
                break;
            case 0x03: /* ^C */
                fputs_raw("^C\n");
                buf[0] = 0;
                return;
            default:
                if (isprint(c) && pos < CONSOLE_LINE_LEN - 1) {
                    buf[pos++] = (char)c;
                    putchar(c);
                }
                break;
        }
    }
}

void console_start(void) {
    static char line[CONSOLE_LINE_LEN];
    static char scratch[CONSOLE_LINE_LEN];

    printf("entering the TinyKernel shell, type 'help' for a list of commands\n");
    for (;;) {
        fputs_raw("] ");
        read_line(line);
#if CONSOLE_HISTORY > 0
        history_add(line);
#endif
        strlcpy(scratch, line, sizeof(scratch));
        console_run_line(scratch);
    }
}

static int cmd_help(int argc, char **argv) {
    printf("commands:\n");
    for (const struct console_cmd *c = __start_tk_commands; c != __stop_tk_commands; c++)
        printf("  %-10s %s\n", c->name, c->help ? c->help : "");
    return 0;
}

static int cmd_echo(int argc, char **argv) {
    for (int i = 1; i < argc; i++)
        printf("%s%s", argv[i], i + 1 < argc ? " " : "");
    printf("\n");
    return 0;
}

STATIC_COMMAND("help", "this list", cmd_help)
STATIC_COMMAND("echo", "print the arguments", cmd_echo)
