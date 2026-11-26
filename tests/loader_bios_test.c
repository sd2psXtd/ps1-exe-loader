#include <assert.h>
#include <stdio.h>
#include "loader_bios.h"

static uint32_t warmboot, kernel_word, table_word, cd_handler;
static unsigned events, heap_words, disables;
static int hook_active;
static uint32_t jal(uint32_t address) { return 0x0c000000U | ((address >> 2) & 0x03ffffffU); }

uint32_t loader_bios_read32(uint32_t address) {
    if (address == 0xa0000480U) return warmboot;
    if (address == warmboot + 48) return kernel_word;
    if (address == warmboot + 56) return table_word;
    assert(address == 0xa0000488U);
    return cd_handler;
}
void loader_bios_write32(uint32_t address, uint32_t value) {
    if (address == 0xa0000488U) {
        assert(events == 8 || events == 9);
        assert(value == (events == 8 ? 0x801f7000U : 0xbfc12340U));
        cd_handler = value;
        hook_active = events == 8;
        return;
    }
    /* No restore write may escape kernel RAM into an executable or loader. */
    assert(address == 0xa000e000U + heap_words * 4 && value == 0);
    assert(address < 0xa0010000U && events == 0);
    ++heap_words;
}
void loader_bios_write16(uint32_t address, uint16_t value) {
    assert((address == 0xbf801070U || address == 0xbf801074U) && value == 0);
}
void loader_bios_disable_interrupts(void) { ++disables; }
uint32_t loader_bios_cd_hook_address(void) { return 0x801f7000U; }
void loader_bios_skip_cd(void) { assert(0); }
void loader_bios_copy_rom(uint32_t address) {
    assert(heap_words == 2048 && disables == 1);
    assert(address == (events == 0 ? 0xbfc12000U : 0xbfc12100U));
    assert(events < 2);
    ++events;
}
uint32_t loader_bios_a0(uint32_t function, uint32_t a0, uint32_t a1, uint32_t a2) {
    switch (events) {
    case 2: assert(function == 0x44 && a0 == 0 && a1 == 0 && a2 == 0); break;
    case 3: assert(function == 0x45); break;
    case 8:
        assert(function == 0x9c && a0 == 16 && a1 == 4 && a2 == 0x801fff00U);
        assert(hook_active && cd_handler == 0x801f7000U);
        break;
    case 9:
        assert(function == 0x9f && a0 == 8 && !hook_active && cd_handler == 0xbfc12340U);
        break;
    default: assert(0);
    }
    ++events;
    return 0;
}
uint32_t loader_bios_b0(uint32_t function, uint32_t a0, uint32_t a1, uint32_t a2) {
    assert(events == 6 && function == 0x18 && !a0 && !a1 && !a2);
    ++events;
    return 0;
}
uint32_t loader_bios_c0(uint32_t function, uint32_t a0, uint32_t a1, uint32_t a2) {
    assert(!a0 && !a1 && !a2);
    assert((events == 4 && function == 0x1c) || (events == 5 && function == 7) ||
           (events == 7 && function == 0x12));
    ++events;
    return 0;
}
static void reset(void) {
    warmboot = 0xbfc10000U;
    kernel_word = jal(0xbfc12000U);
    table_word = jal(0xbfc12100U);
    cd_handler = 0xbfc12340U;
    events = heap_words = disables = 0;
    hook_active = 0;
}
int main(void) {
    reset();
    assert(loader_bios_restore() == 0);
    assert(events == 10 && disables == 2 && heap_words == 2048 && !hook_active);
    /* Unsupported/damaged BIOS patterns fail before copying code or clearing RAM. */
    for (unsigned bad = 0; bad < 6; ++bad) {
        reset();
        switch (bad) {
        case 0: warmboot = 0x80010000U; break;
        case 1: warmboot |= 1; break;
        case 2: warmboot = 0xbfc7fff0U; break;
        case 3: kernel_word = 0; break;
        case 4: table_word = 0x08000000U; break; /* J is not JAL */
        case 5: kernel_word = jal(0xbf801810U); break;
        }
        assert(loader_bios_restore() < 0);
        assert(events == 0 && heap_words == 0 && disables == 1 && !hook_active);
    }
    puts("BIOS restore tests passed: kernel-only writes, ROM validation, restore order, temporary CD hook");
}
