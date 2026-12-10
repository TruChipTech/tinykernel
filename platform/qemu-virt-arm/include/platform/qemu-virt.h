/* QEMU virt machine memory map (hw/arm/virt.c) */
#pragma once

#define GICD_BASE       0x08000000
#define GICC_BASE       0x08010000
#define UART0_BASE      0x09000000
#define RTC_BASE        0x09010000
#define VIRTIO_BASE     0x0a000000

#define ARM_GENERIC_TIMER_VIRT_INT 27
#define UART0_INT       (32 + 1)
#define VIRTIO0_INT     (32 + 16)

#define SGI_RESCHEDULE  0
#define SGI_HALT        1
