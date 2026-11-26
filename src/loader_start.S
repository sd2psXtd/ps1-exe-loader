.set noreorder
#include "loader_layout.h"
.section .text.start,"ax",@progbits
.globl _loader_start
.ent _loader_start
_loader_start:
    b loader_common_start
    move $a0, $zero
.globl _loader_chain_start
_loader_chain_start:
    # Fixed entry at PSX_LOADER_CHAIN_ENTRY; request is outside BSS and stack.
    lui $a0, (PSX_LOADER_REQUEST_ADDRESS >> 16)
    ori $a0, $a0, (PSX_LOADER_REQUEST_ADDRESS & 0xffff)
loader_common_start:
    mtc0 $zero, $12
    nop
    nop
    la $sp, PSX_LOADER_STACK_POINTER
    la $t0, __bss_start
    la $t1, __bss_end
1:
    beq $t0, $t1, 2f
    nop
    sw $zero, 0($t0)
    b 1b
    addiu $t0, $t0, 4
2:
    jal loader_main
    nop
3:
    b 3b
    nop
.end _loader_start
.section .note.GNU-stack,"",@progbits
