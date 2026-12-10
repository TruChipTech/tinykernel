/* TinyKernel - assembly helpers */
#pragma once

#define FUNCTION(x) .global x; .type x, %function; x:
#define LOCAL_FUNCTION(x) .type x, %function; x:
#define DATA(x) .global x; .type x, %object; x:
#define END_FUNCTION(x) .size x, . - x
#define END_DATA(x) .size x, . - x
