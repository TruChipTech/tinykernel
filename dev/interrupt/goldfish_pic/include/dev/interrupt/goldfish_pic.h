/*
 * TinyKernel - Goldfish interrupt controller
 *
 * One or more controllers of 32 inputs each, at consecutive 4 KiB register
 * blocks.  Interrupt number = 32 * controller + input.  How the controller
 * outputs reach the cpu is up to the platform, which calls
 * goldfish_pic_dispatch() for the controller that raised its output.
 */
#pragma once
#include <tk/types.h>

#define GOLDFISH_PIC_IRQ(pic, input) (32 * (pic) + (input))

void goldfish_pic_init(uintptr_t base, unsigned int num_pics);
void goldfish_pic_dispatch(unsigned int pic);
