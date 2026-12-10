/* TinyKernel - MMIO register access */
#pragma once

#include <tk/types.h>

#define REG64(addr) (*(volatile uint64_t *)(uintptr_t)(addr))
#define REG32(addr) (*(volatile uint32_t *)(uintptr_t)(addr))
#define REG16(addr) (*(volatile uint16_t *)(uintptr_t)(addr))
#define REG8(addr)  (*(volatile uint8_t *)(uintptr_t)(addr))

#define RMWREG32(addr, startbit, width, val) \
    (REG32(addr) = (REG32(addr) & ~(((1u << (width)) - 1) << (startbit))) | ((uint32_t)(val) << (startbit)))

static inline uint32_t readl(uintptr_t a) { return REG32(a); }
static inline void writel(uint32_t v, uintptr_t a) { REG32(a) = v; }
static inline uint16_t readw(uintptr_t a) { return REG16(a); }
static inline void writew(uint16_t v, uintptr_t a) { REG16(a) = v; }
static inline uint8_t readb(uintptr_t a) { return REG8(a); }
static inline void writeb(uint8_t v, uintptr_t a) { REG8(a) = v; }
