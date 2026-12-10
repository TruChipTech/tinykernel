#pragma once
#include <stddef.h>
#include <stdarg.h>
#include <tk/compiler.h>

#define EOF (-1)

int printf(const char *fmt, ...) __PRINTFLIKE(1, 2);
int vprintf(const char *fmt, va_list ap);
int snprintf(char *str, size_t len, const char *fmt, ...) __PRINTFLIKE(3, 4);
int vsnprintf(char *str, size_t len, const char *fmt, va_list ap);
int sprintf(char *str, const char *fmt, ...) __PRINTFLIKE(2, 3);
int puts(const char *s);
int putchar(int c);
int getchar(void);          /* blocks until a character arrives */

/* generic formatter: 'out' is called with pieces of output */
typedef int (*_printf_engine_output_func)(const char *str, size_t len, void *state);
int _printf_engine(_printf_engine_output_func out, void *state, const char *fmt, va_list ap);
