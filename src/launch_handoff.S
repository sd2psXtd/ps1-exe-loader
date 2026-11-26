.set noreorder
#include "loader_layout.h"
.text
.globl app_exe_handoff
.ent app_exe_handoff
app_exe_handoff:
    # Flush the newly copied loader's instructions using the existing stack.
    jal 0xa0
    addiu $t1, $zero, 0x44
    lui $t0, (PSX_LOADER_CHAIN_ENTRY >> 16)
    ori $t0, $t0, (PSX_LOADER_CHAIN_ENTRY & 0xffff)
    jr $t0
    nop
.end app_exe_handoff
.section .note.GNU-stack,"",@progbits
