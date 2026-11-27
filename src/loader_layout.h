#ifndef PSX_LOADER_LAYOUT_H
#define PSX_LOADER_LAYOUT_H

/* Loading-time contract shared by FreePSXBoot and the MCTest browser.
 * Plain integer macros are also consumed by assembly and Python build tools.
 * End addresses are exclusive. The target owns RAM after the final handoff. */
#define PSX_EXE_RAM_START 0x80010000
#define PSX_BOOTSTRAP_ADDRESS 0x801e0000
#define PSX_BOOTSTRAP_LIMIT 0x801e8000
#define PSX_LOADER_ADDRESS 0x801f1000
#define PSX_EXE_RAM_LIMIT PSX_LOADER_ADDRESS
/* An image may extend past the loader up to PSX_EXE_HIGH_LIMIT (YAREXE
 * Net Yaroze builds reach 0x801fa000): the loader stages the part at or above
 * PSX_EXE_RAM_LIMIT in VRAM (x >= PSX_EXE_TAIL_VRAM_X, 1 KiB per row) and a
 * copier placed right after the image moves it into place at the handoff.
 * The copier ends below PSX_EXE_HIGH_LIMIT + PSX_EXE_TAIL_COPIER_MAX, which
 * leaves the loader stack its top 7.75 KiB while the copier is installed. */
#define PSX_EXE_HIGH_LIMIT 0x801fe000
#define PSX_EXE_TAIL_COPIER_MAX 0x100
#define PSX_EXE_TAIL_VRAM_X 0x200
#define PSX_LOADER_CHAIN_ENTRY 0x801f1008
#define PSX_LOADER_REQUEST_ADDRESS 0x801f8000
#define PSX_LOADER_REQUEST_LIMIT 0x801f8100
#define PSX_LOADER_STACK_BOTTOM PSX_LOADER_REQUEST_LIMIT
#define PSX_LOADER_STACK_POINTER 0x801fffe0
#define PSX_LOADER_STACK_TOP 0x80200000

#endif
