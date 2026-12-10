/*
 * TinyKernel - Goldfish RTC used as the system timer
 *
 * A 64-bit nanosecond counter with one alarm: a true one-shot, so the kernel
 * is tickless.  Provides platform_current_time(), platform_timer_set_oneshot()
 * and platform_timer_cancel().
 */
#pragma once
#include <tk/types.h>

void goldfish_rtc_init(uintptr_t base, unsigned int irq);
