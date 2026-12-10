/*
 * TinyKernel - atomic fallbacks for ARMv6-M
 *
 * A Cortex-M0 has no exclusive load/store instructions, so GCC turns the
 * __atomic builtins into library calls.  On a uniprocessor, masking
 * interrupts around the operation is all it takes.
 */
#include <arch/arm_m.h>
#include <arch.h>

#if ARM_M_ARMV6M

#define ATOMIC_BODY(type, op_expr, ret_new) \
    bool were_disabled = arch_ints_disabled(); \
    arch_disable_ints(); \
    type old = *ptr; \
    type new = (op_expr); \
    *ptr = new; \
    if (!were_disabled) \
        arch_enable_ints(); \
    return (ret_new) ? new : old;

#define ATOMIC_OPS(n, type) \
    type tk_atomic_fetch_add_##n(volatile type *ptr, type val, int mo) __asm__("__atomic_fetch_add_" #n); \
    type tk_atomic_fetch_add_##n(volatile type *ptr, type val, int mo) { ATOMIC_BODY(type, old + val, 0) } \
    type tk_atomic_add_fetch_##n(volatile type *ptr, type val, int mo) __asm__("__atomic_add_fetch_" #n); \
    type tk_atomic_add_fetch_##n(volatile type *ptr, type val, int mo) { ATOMIC_BODY(type, old + val, 1) } \
    type tk_atomic_fetch_sub_##n(volatile type *ptr, type val, int mo) __asm__("__atomic_fetch_sub_" #n); \
    type tk_atomic_fetch_sub_##n(volatile type *ptr, type val, int mo) { ATOMIC_BODY(type, old - val, 0) } \
    type tk_atomic_sub_fetch_##n(volatile type *ptr, type val, int mo) __asm__("__atomic_sub_fetch_" #n); \
    type tk_atomic_sub_fetch_##n(volatile type *ptr, type val, int mo) { ATOMIC_BODY(type, old - val, 1) } \
    type tk_atomic_fetch_or_##n(volatile type *ptr, type val, int mo) __asm__("__atomic_fetch_or_" #n); \
    type tk_atomic_fetch_or_##n(volatile type *ptr, type val, int mo) { ATOMIC_BODY(type, old | val, 0) } \
    type tk_atomic_or_fetch_##n(volatile type *ptr, type val, int mo) __asm__("__atomic_or_fetch_" #n); \
    type tk_atomic_or_fetch_##n(volatile type *ptr, type val, int mo) { ATOMIC_BODY(type, old | val, 1) } \
    type tk_atomic_fetch_and_##n(volatile type *ptr, type val, int mo) __asm__("__atomic_fetch_and_" #n); \
    type tk_atomic_fetch_and_##n(volatile type *ptr, type val, int mo) { ATOMIC_BODY(type, old & val, 0) } \
    type tk_atomic_and_fetch_##n(volatile type *ptr, type val, int mo) __asm__("__atomic_and_fetch_" #n); \
    type tk_atomic_and_fetch_##n(volatile type *ptr, type val, int mo) { ATOMIC_BODY(type, old & val, 1) } \
    type tk_atomic_exchange_##n(volatile type *ptr, type val, int mo) __asm__("__atomic_exchange_" #n); \
    type tk_atomic_exchange_##n(volatile type *ptr, type val, int mo) { ATOMIC_BODY(type, val, 0) } \
    bool tk_atomic_compare_exchange_##n(volatile type *ptr, type *expected, type desired, bool weak, \
                                        int success, int failure) __asm__("__atomic_compare_exchange_" #n); \
    bool tk_atomic_compare_exchange_##n(volatile type *ptr, type *expected, type desired, bool weak, \
                                        int success, int failure) { \
        bool were_disabled = arch_ints_disabled(); \
        arch_disable_ints(); \
        type old = *ptr; \
        bool ok = (old == *expected); \
        if (ok) \
            *ptr = desired; \
        else \
            *expected = old; \
        if (!were_disabled) \
            arch_enable_ints(); \
        return ok; \
    }

ATOMIC_OPS(1, uint8_t)
ATOMIC_OPS(2, uint16_t)
ATOMIC_OPS(4, uint32_t)

#endif
