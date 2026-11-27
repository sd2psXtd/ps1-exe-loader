# Tail copier for images that extend past the loader (PSX_EXE_HIGH_LIMIT).
# Position independent: loader.c copies loader_tail_begin..loader_tail_end
# right after the loaded image, its parameter block after it, flushes the
# cache and calls it with a0 = parameters. It reads the staged tail back from
# VRAM over the loader (which it overwrites), then enters the program through
# BIOS FlushCache like loader_handoff. No stack, no loader code is used.
#   params: dest, words to store, words to read, VRAM xy, VRAM wh, pc, gp, sp
.set noreorder
.set noat
.text
.balign 4
.globl loader_tail_begin
.globl loader_tail_end
.ent loader_tail_begin
loader_tail_begin:
    lw $t0, 0($a0)
    lw $t1, 4($a0)
    lw $t2, 8($a0)
    lw $t3, 12($a0)
    lw $t4, 16($a0)
    lw $t5, 20($a0)
    lw $t6, 24($a0)
    lw $t7, 28($a0)
    lui $t8, 0x1f80
    lui $t9, 0x1400              # GPUSTAT 26|28: ready for a command word
1:  lw $v0, 0x1814($t8)
    nop
    and $v0, $v0, $t9
    beqz $v0, 1b
    nop
    lui $v0, 0x0100              # GP0 01h: clear cache
    sw $v0, 0x1810($t8)
2:  lw $v0, 0x1814($t8)
    nop
    and $v0, $v0, $t9
    beqz $v0, 2b
    nop
    lui $v0, 0xc000              # GP0 C0h: VRAM -> CPU
    sw $v0, 0x1810($t8)
    sw $t3, 0x1810($t8)
    sw $t4, 0x1810($t8)
    lui $t9, 0x0800              # GPUSTAT 27: ready to send VRAM to CPU
3:  lw $v0, 0x1814($t8)
    nop
    and $v0, $v0, $t9
    beqz $v0, 3b
    nop
4:  lw $v0, 0x1810($t8)          # GPUREAD (the whole rectangle is read)
    addiu $t2, $t2, -1
    beqz $t1, 5f
    nop
    sw $v0, 0($t0)
    addiu $t0, $t0, 4
    addiu $t1, $t1, -1
5:  bnez $t2, 4b
    nop
    move $ra, $t5
    move $gp, $t6
    move $sp, $t7
    move $a0, $zero
    move $a1, $zero
    j 0xa0
    addiu $t1, $zero, 0x44
loader_tail_end:
.end loader_tail_begin
.section .note.GNU-stack,"",@progbits
