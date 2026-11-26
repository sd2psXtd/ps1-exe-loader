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
#define PSX_LOADER_CHAIN_ENTRY 0x801f1008
#define PSX_LOADER_REQUEST_ADDRESS 0x801f8000
#define PSX_LOADER_REQUEST_LIMIT 0x801f8100
#define PSX_LOADER_STACK_BOTTOM PSX_LOADER_REQUEST_LIMIT
#define PSX_LOADER_STACK_POINTER 0x801fffe0
#define PSX_LOADER_STACK_TOP 0x80200000

#endif
