/* TinyKernel - VGA text mode console (output only), mirrors the serial console */
#include <platform/pc.h>
#include <arch/x86.h>
#include <string.h>

#if PC_VGA_CONSOLE

#define VGA_BASE  ((volatile uint16_t *)0xb8000)
#define COLS 80
#define ROWS 25
#define ATTR 0x0700 /* light grey on black */

static unsigned col, row;

static void update_cursor(void) {
    unsigned pos = row * COLS + col;
    outp(0x3d4, 14);
    outp(0x3d5, (uint8_t)(pos >> 8));
    outp(0x3d4, 15);
    outp(0x3d5, (uint8_t)pos);
}

static void scroll(void) {
    volatile uint16_t *v = VGA_BASE;
    for (unsigned i = 0; i < (ROWS - 1) * COLS; i++)
        v[i] = v[i + COLS];
    for (unsigned i = (ROWS - 1) * COLS; i < ROWS * COLS; i++)
        v[i] = ATTR | ' ';
    row = ROWS - 1;
}

void vga_init(void) {
    volatile uint16_t *v = VGA_BASE;
    for (unsigned i = 0; i < ROWS * COLS; i++)
        v[i] = ATTR | ' ';
    col = row = 0;
    update_cursor();
}

void vga_putc(char c) {
    switch (c) {
        case '\n':
            row++;
            break;
        case '\r':
            col = 0;
            break;
        case '\b':
            if (col)
                col--;
            break;
        case '\t':
            col = (col + 8) & ~7u;
            break;
        default:
            VGA_BASE[row * COLS + col] = (uint16_t)(ATTR | (unsigned char)c);
            col++;
            break;
    }
    if (col >= COLS) {
        col = 0;
        row++;
    }
    if (row >= ROWS)
        scroll();
    if (c == '\n' || c == '\r' || c == '\b')
        update_cursor();
}

#else
void vga_init(void) {}
void vga_putc(char c) {}
#endif
