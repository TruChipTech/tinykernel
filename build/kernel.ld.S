/*
 * TinyKernel generic linker script (run through cpp).
 *
 * RAM-only image:   MEMBASE, MEMSIZE, KERNEL_LOAD_OFFSET
 * XIP image:        additionally ROMBASE, ROMSIZE (text+rodata in ROM,
 *                   .data copied to RAM by the arch start code)
 */
ENTRY(_start)

#ifdef ROMBASE
MEMORY {
    rom (rx)  : ORIGIN = ROMBASE, LENGTH = ROMSIZE
    ram (rwx) : ORIGIN = MEMBASE, LENGTH = MEMSIZE
}
#define TEXT rom
#else
MEMORY {
    ram (rwx) : ORIGIN = MEMBASE + KERNEL_LOAD_OFFSET, LENGTH = MEMSIZE - KERNEL_LOAD_OFFSET
}
#define TEXT ram
#endif

#define TABLE(name) \
    . = ALIGN(8); __start_##name = .; KEEP(*(name)) __stop_##name = .;

SECTIONS
{
    .text : {
        __code_start = .;
        KEEP(*(.text.boot.vectab))
        KEEP(*(.text.boot))
        *(.text .text.* .gnu.linkonce.t.*)
        . = ALIGN(8);
        __code_end = .;
    } > TEXT

    .rodata : ALIGN(8) {
        __rodata_start = .;
        *(.rodata .rodata.* .gnu.linkonce.r.* .srodata .srodata.*)
        TABLE(tk_init)
        TABLE(tk_commands)
        TABLE(tk_apps)
        TABLE(tk_tests)
        . = ALIGN(8);
        __rodata_end = .;
    } > TEXT

    .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } > TEXT
    .ARM.exidx : { __exidx_start = .; *(.ARM.exidx* .gnu.linkonce.armexidx.*) __exidx_end = .; } > TEXT

    .data : ALIGN(16) {
        __data_start = .;
        *(.data .data.* .gnu.linkonce.d.*)
        . = ALIGN(8);
        PROVIDE(__global_pointer$ = . + 0x800);
        *(.sdata .sdata.* .got .got.*)
        . = ALIGN(16);
        __data_end = .;
    } > ram AT> TEXT
    __data_lma = LOADADDR(.data);

    .bss (NOLOAD) : ALIGN(16) {
        __bss_start = .;
        *(.sbss .sbss.* .bss .bss.* COMMON)
        . = ALIGN(16);
        __bss_end = .;
    } > ram

    . = ALIGN(16);
    _end = .;
    _end_of_ram = MEMBASE + MEMSIZE;

    /DISCARD/ : { *(.comment) *(.note .note.*) *(.eh_frame .eh_frame_hdr) *(.riscv.attributes) *(.ARM.attributes) *(.MIPS.abiflags) *(.reginfo) *(.interp) *(.dynamic) *(.dynsym) *(.dynstr) *(.hash) *(.gnu.hash) }
}
