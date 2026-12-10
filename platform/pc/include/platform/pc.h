/* TinyKernel - PC platform definitions */
#pragma once

#include <tk/types.h>

/*
 * Interrupt numbers for register_int_handler() are cpu vector - 32:
 *   0..15   legacy ISA interrupts through the two 8259 PICs
 *   16..223 delivered directly by the local APIC
 */
#define PC_NUM_INTS         224
#define INT_PIT             0
#define INT_KEYBOARD        1
#define INT_COM2            3
#define INT_COM1            4
#define INT_RTC             8
#define INT_APIC_TIMER      (0xf0 - 32)
#define INT_APIC_SPURIOUS   (0xff - 32)

#define COM1_BASE           0x3f8
#define COM1_CLOCK          1843200

#define LAPIC_DEFAULT_BASE  0xfee00000u

/* interrupts.c */
void pc_interrupts_init(void);
bool pc_lapic_present(void);
uint32_t lapic_read(unsigned reg);
void lapic_write(unsigned reg, uint32_t val);

/* timer.c */
void pc_timer_init(void);

/* vga.c */
void vga_init(void);
void vga_putc(char c);
