/* TinyKernel - x86 32-bit boot code (Multiboot 1) */
#define __ASSEMBLY__ 1
#include <tk/asm.h>
#include <arch/x86.h>

#define MB_MAGIC 0x1BADB002
/* page align modules | want memory info | use the address fields below (a.out kludge) */
#define MB_FLAGS 0x00010003

.section .text.boot, "ax"
.code32
.align 4
multiboot_header:
    .long MB_MAGIC
    .long MB_FLAGS
    .long -(MB_MAGIC + MB_FLAGS)
    .long multiboot_header      /* header_addr */
    .long __code_start          /* load_addr */
    .long __data_end            /* load_end_addr */
    .long _end                  /* bss_end_addr */
    .long _start                /* entry_addr */

/* entered in protected mode, paging off, eax = magic, ebx = multiboot info */
FUNCTION(_start)
    cli
    cld
    movl    %eax, %ebp
    movl    %ebx, %esi

    /* clear .bss (also holds the page tables and the boot stack) */
    movl    $__bss_start, %edi
    movl    $__bss_end, %ecx
    subl    %edi, %ecx
    shrl    $2, %ecx
    xorl    %eax, %eax
    rep stosl

    movl    %ebp, x86_multiboot_magic
    movl    %esi, x86_multiboot_info
    movl    $__boot_stack_top, %esp

    /* identity map 4 GiB with 4 MiB pages */
    xorl    %ecx, %ecx
    movl    $0x83, %eax             /* present | writable | large */
1:  movl    %eax, x86_pd(, %ecx, 4)
    addl    $0x400000, %eax
    incl    %ecx
    cmpl    $1024, %ecx
    jne     1b

    movl    %cr4, %eax
    orl     $X86_CR4_PSE, %eax
    movl    %eax, %cr4
    movl    $x86_pd, %eax
    movl    %eax, %cr3
    movl    %cr0, %eax
    orl     $(X86_CR0_PG | X86_CR0_WP), %eax
    movl    %eax, %cr0

    /* our own descriptor table */
    lgdt    x86_gdtr
    ljmp    $X86_CODE_SELECTOR, $1f
1:  movw    $X86_DATA_SELECTOR, %ax
    movw    %ax, %ds
    movw    %ax, %es
    movw    %ax, %ss
    movw    %ax, %fs
    movw    %ax, %gs

    xorl    %ebp, %ebp
    pushl   $0                      /* fake return address ends backtraces */
    call    tk_main
1:  hlt
    jmp     1b
END_FUNCTION(_start)

.section .data
.align 4
DATA(x86_multiboot_magic)
    .long 0
DATA(x86_multiboot_info)
    .long 0
    .word 0
x86_gdtr:
    .word 4 * 8 - 1
    .long x86_gdt

.section .bss
.align 4096
DATA(x86_pd)
    .skip 4096
__boot_stack:
    .skip 8192
__boot_stack_top:
