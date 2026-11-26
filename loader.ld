OUTPUT_ARCH(mips)
ENTRY(_loader_start)
INCLUDE loader-layout.ld
SECTIONS {
    . = PSX_LOADER_ADDRESS;
    .text : { KEEP(*(.text.start)) *(.text .text.*) }
    .rodata : { *(.rodata .rodata.*) }
    .data : { *(.data .data.*) *(.sdata .sdata.*) }
    . = ALIGN(4);
    __bss_start = .;
    .bss (NOLOAD) : { *(.bss .bss.*) *(.sbss .sbss.*) *(COMMON) . = ALIGN(4); }
    __bss_end = .;
    ASSERT(_loader_start == PSX_LOADER_ADDRESS, "Loader entry differs from shared layout")
    ASSERT(_loader_chain_start == PSX_LOADER_CHAIN_ENTRY, "Loader chain entry differs from shared layout")
    ASSERT(__bss_end <= PSX_LOADER_REQUEST_ADDRESS, "Loader overlaps launch request")
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.gnu.attributes) }
}
