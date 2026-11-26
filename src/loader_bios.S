.set noreorder
.text
.globl loader_bios_disable_interrupts
loader_bios_disable_interrupts:
    mtc0 $zero, $12
    mtc0 $zero, $7             # No inherited COP0 debug breakpoint.
    nop
    jr $ra
    nop

# o32: selector,a0,a1,a2 -> BIOS: t1,a0,a1,a2. Tail-call keeps caller RA.
.macro bios_call name, vector
.globl \name
\name:
    move $t1, $a0
    move $a0, $a1
    move $a1, $a2
    move $a2, $a3
    j \vector
    nop
.endm
bios_call loader_bios_a0, 0xa0
bios_call loader_bios_b0, 0xb0
bios_call loader_bios_c0, 0xc0

# Retail BIOS SetConf calls A0(A2h) from its CD setup routine. Unwind that
# routine's 24-byte frame and return directly to SetConf, avoiding CD events
# and IRQ enabling. This is tonyhax's established FakeEnqueueCdIntr technique.
.globl loader_bios_skip_cd
loader_bios_skip_cd:
    lw $ra, 0x14($sp)
    addiu $sp, $sp, 0x18
    jr $ra
    nop
.section .note.GNU-stack,"",@progbits
