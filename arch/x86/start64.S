/* TinyKernel - x86-64 boot code (Multiboot 1 entry in 32-bit mode, then long mode) */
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

/* entered in 32-bit protected mode, paging off, eax = magic, ebx = multiboot info */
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

    /* is long mode available? */
    movl    $0x80000000, %eax
    cpuid
    cmpl    $0x80000001, %eax
    jb      no_long_mode
    movl    $0x80000001, %eax
    cpuid
    testl   $(1 << 29), %edx
    jz      no_long_mode

    /* identity map 4 GiB with 2 MiB pages: pml4[0] -> pdpt[0..3] -> 4 page directories */
    movl    $(x86_pdpt + 3), x86_pml4
    movl    $(x86_pd + 3), %eax
    movl    %eax, x86_pdpt
    addl    $0x1000, %eax
    movl    %eax, x86_pdpt + 8
    addl    $0x1000, %eax
    movl    %eax, x86_pdpt + 16
    addl    $0x1000, %eax
    movl    %eax, x86_pdpt + 24
    xorl    %ecx, %ecx
    movl    $0x83, %eax             /* present | writable | large */
1:  movl    %eax, x86_pd(, %ecx, 8)
    addl    $0x200000, %eax
    incl    %ecx
    cmpl    $2048, %ecx
    jne     1b

    movl    %cr4, %eax
    orl     $X86_CR4_PAE, %eax
    movl    %eax, %cr4
    movl    $x86_pml4, %eax
    movl    %eax, %cr3
    movl    $X86_MSR_EFER, %ecx
    rdmsr
    orl     $X86_EFER_LME, %eax
    wrmsr
    movl    %cr0, %eax
    orl     $(X86_CR0_PG | X86_CR0_WP), %eax
    movl    %eax, %cr0              /* long mode (compatibility sub-mode) is now active */

    lgdt    x86_gdtr
    ljmp    $X86_CODE_SELECTOR, $start64

no_long_mode:
    hlt
    jmp     no_long_mode

.code64
start64:
    movw    $X86_DATA_SELECTOR, %ax
    movw    %ax, %ds
    movw    %ax, %es
    movw    %ax, %ss
    xorl    %eax, %eax
    movw    %ax, %fs
    movw    %ax, %gs

    movq    $__boot_stack_top, %rsp
    xorl    %ebp, %ebp
    pushq   $0                      /* fake return address: ends backtraces, aligns the stack */
    call    tk_main
1:  hlt
    jmp     1b
END_FUNCTION(_start)

.section .data
.align 8
DATA(x86_multiboot_magic)
    .long 0
DATA(x86_multiboot_info)
    .long 0
    .word 0
x86_gdtr:
    .word 5 * 8 - 1
    .long x86_gdt
    .long 0

.section .bss
.align 4096
DATA(x86_pml4)
    .skip 4096
DATA(x86_pdpt)
    .skip 4096
DATA(x86_pd)
    .skip 4 * 4096
__boot_stack:
    .skip 8192
__boot_stack_top:
