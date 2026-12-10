/* TinyKernel - Xilinx Zynq-7000 memory map */
#pragma once

#define UART0_BASE      0xe0000000
#define UART1_BASE      0xe0001000
#define SLCR_BASE       0xf8000000
#define MPCORE_BASE     0xf8f00000
#define GICC_BASE       (MPCORE_BASE + 0x0100)
#define GTIMER_BASE     (MPCORE_BASE + 0x0200)
#define GICD_BASE       (MPCORE_BASE + 0x1000)

#define UART0_INT       59
#define UART1_INT       82

#define SLCR_UNLOCK         (SLCR_BASE + 0x008)
#define SLCR_UNLOCK_KEY     0xdf0d
#define SLCR_PSS_RST_CTRL   (SLCR_BASE + 0x200)
