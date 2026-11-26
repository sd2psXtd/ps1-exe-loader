/* MIT. WarmBoot subset informed by PSX-SPX and tonyhax's bios_reinitialize:
 * https://github.com/socram8888/tonyhax/blob/6c9d18ccbdfd3ffc3dc5f0eb373a50600199e208/loader/bios.c
 * The CD-tail stack unwind in loader_bios.S follows its FakeEnqueueCdIntr.
 */
#include "loader_bios.h"

#ifdef LOADER_BIOS_TEST
extern uint32_t loader_bios_read32(uint32_t address);
extern void loader_bios_write32(uint32_t address, uint32_t value);
extern void loader_bios_write16(uint32_t address, uint16_t value);
extern void loader_bios_copy_rom(uint32_t address);
extern uint32_t loader_bios_cd_hook_address(void);
#else
static uint32_t loader_bios_read32(uint32_t address) {
    return *(volatile uint32_t *)(uintptr_t)address;
}
static void loader_bios_write32(uint32_t address, uint32_t value) {
    *(volatile uint32_t *)(uintptr_t)address = value;
}
static void loader_bios_write16(uint32_t address, uint16_t value) {
    *(volatile uint16_t *)(uintptr_t)address = value;
}
static void loader_bios_copy_rom(uint32_t address) {
    ((void (*)(void))(uintptr_t)address)();
}
static uint32_t loader_bios_cd_hook_address(void) {
    return (uint32_t)(uintptr_t)loader_bios_skip_cd;
}
#endif

static int in_rom(uint32_t address) {
    return !(address & 3U) && (address & 0x1fffffffU) >= 0x1fc00000U &&
           (address & 0x1fffffffU) < 0x1fc80000U &&
           (address >> 29 == 0 || address >> 29 == 4 || address >> 29 == 5);
}
static uint32_t jal_target(uint32_t pc, uint32_t word) {
    if (word >> 26 != 3) return 0;
    uint32_t target = ((pc + 4) & 0xf0000000U) | ((word & 0x03ffffffU) << 2);
    return in_rom(target) ? target : 0;
}

int loader_bios_restore(void) {
    /* Do not use EnterCriticalSection: its syscall handler may be corrupted by
     * the exploit. Both ROM helpers are validated before changing kernel RAM. */
    loader_bios_disable_interrupts();
    loader_bios_write16(0xbf801074U, 0);
    uint32_t warmboot = loader_bios_read32(0xa0000480U); /* A0(A0h) table entry */
    if (!in_rom(warmboot) || (warmboot & 0x1fffffffU) > 0x1fc7ffc0U) return -1;
    uint32_t kernel = jal_target(warmboot + 48, loader_bios_read32(warmboot + 48));
    uint32_t table = jal_target(warmboot + 56, loader_bios_read32(warmboot + 56));
    if (!kernel || !table) return -1;

    for (uint32_t address = 0xa000e000U; address < 0xa0010000U; address += 4)
        loader_bios_write32(address, 0);
    loader_bios_copy_rom(kernel);
    loader_bios_copy_rom(table);
    loader_bios_a0(0x44, 0, 0, 0); /* Flush freshly restored RAM code. */
    loader_bios_a0(0x45, 0, 0, 0); /* A/B/C vectors */
    loader_bios_c0(0x1c, 0, 0, 0); /* Adjust A0 table */
    loader_bios_c0(0x07, 0, 0, 0); /* Exception vector */
    loader_bios_b0(0x18, 0, 0, 0); /* Default exception exit, no stale hook */
    loader_bios_write16(0xbf801070U, 0);
    loader_bios_c0(0x12, 0, 0, 0); /* Retail dummy TTY and device tables */

    /* SetConf rebuilds the kernel allocator, IRQ chains, events and threads.
     * Skip its CD reinitialization tail: no disc is needed to launch an MMCE
     * program. The hook must only exist during this call. */
    uint32_t cd_handler = loader_bios_read32(0xa0000488U); /* A0(A2h) */
    loader_bios_write32(0xa0000488U, loader_bios_cd_hook_address());
    loader_bios_a0(0x9c, 0x10, 4, 0x801fff00U);
    loader_bios_write32(0xa0000488U, cd_handler);
    loader_bios_a0(0x9f, 8, 0, 0); /* BIOS default RAM mirrors */
    loader_bios_disable_interrupts();
    loader_bios_write16(0xbf801074U, 0);
    loader_bios_write16(0xbf801070U, 0);
    return 0;
}
