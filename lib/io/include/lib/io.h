/* TinyKernel - console input/output */
#pragma once

#include <tk/types.h>

/* called by uart drivers from their receive interrupt */
void console_rx_push(char c);
/* read one character; blocks up to 'timeout' */
status_t console_getc(char *c, tk_time_t timeout);
/* write raw bytes to the console (handles \n -> \r\n) */
void console_write(const char *str, size_t len);
