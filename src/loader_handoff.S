.set noreorder
.text
.globl loader_handoff
.ent loader_handoff
loader_handoff:
    lw $ra, 0($a0)
    lw $gp, 4($a0)
    lw $sp, 8($a0)
    move $a0, $zero
    move $a1, $zero
    j 0xa0
    addiu $t1, $zero, 0x44
.end loader_handoff
.section .note.GNU-stack,"",@progbits
