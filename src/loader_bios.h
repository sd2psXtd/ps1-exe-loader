#ifndef LOADER_BIOS_H
#define LOADER_BIOS_H
#include <stdint.h>

/* Restore a retail PS1 kernel without rebooting or overwriting user RAM. */
int loader_bios_restore(void);
uint32_t loader_bios_a0(uint32_t function, uint32_t a0, uint32_t a1, uint32_t a2);
uint32_t loader_bios_b0(uint32_t function, uint32_t a0, uint32_t a1, uint32_t a2);
uint32_t loader_bios_c0(uint32_t function, uint32_t a0, uint32_t a1, uint32_t a2);
void loader_bios_disable_interrupts(void);
void loader_bios_skip_cd(void);
#endif
