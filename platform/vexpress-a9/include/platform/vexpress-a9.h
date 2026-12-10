/* TinyKernel - Versatile Express A9 memory map (legacy motherboard map) */
#pragma once

#define SYSREG_BASE     0x10000000
#define UART0_BASE      0x10009000
#define MPCORE_BASE     0x1e000000
#define GICC_BASE       (MPCORE_BASE + 0x0100)
#define GTIMER_BASE     (MPCORE_BASE + 0x0200)
#define GICD_BASE       (MPCORE_BASE + 0x1000)

#define UART0_INT       (32 + 5)

/* motherboard configuration controller */
#define SYS_CFGDATA     (SYSREG_BASE + 0xa0)
#define SYS_CFGCTRL     (SYSREG_BASE + 0xa4)
#define SYS_CFG_START   (1u << 31)
#define SYS_CFG_WRITE   (1u << 30)
#define SYS_CFG_SHUTDOWN (8u << 20)
#define SYS_CFG_REBOOT  (9u << 20)

#define SGI_RESCHEDULE  0
#define SGI_HALT        1
