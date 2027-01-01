#include <stdint.h>

#include "platform.h"
#include "gpu.h"
#include "mmce/mcfs.h"
#include "sio/sio.h"
#include "psx_exe.h"
#include "link_speed.h"
#include "loader_bios.h"

/* Minimal standalone loader: place the selected PS-X EXE at SD-root BOOT.EXE. */
#ifndef LOADER_PATH
#define LOADER_PATH "BOOT.EXE"
#endif

typedef struct {
    uint32_t pc, gp, sp;
} loader_handoff_t;

extern void loader_handoff(const loader_handoff_t *handoff);

static uint8_t buffer[4096], check[sizeof(buffer)];

/* Bytes at or above PSX_EXE_RAM_LIMIT (the loader's own memory) are staged
 * in VRAM, 1 KiB per row from x = PSX_EXE_TAIL_VRAM_X, y = 0 (the loader draws
 * only at x < 320); loader_tail moves them into place at the handoff. */
enum { TAIL_ROW = 1024 };
static void stage_tail(uint32_t offset, const uint8_t *data, uint32_t length) {
    while (length) {
        uint32_t column = offset % TAIL_ROW, n = TAIL_ROW - column;
        if (n > length) n = length;
        gpu_upload_row(PSX_EXE_TAIL_VRAM_X + column / 2, offset / TAIL_ROW, data, (n + 3U) & ~3U);
        offset += n; data += n; length -= n;
    }
}
static void copy_payload(void *context, uint32_t address,
                         const uint8_t *data, uint32_t length) {
    (void)context;
    uint32_t low = address < PSX_EXE_RAM_LIMIT ? PSX_EXE_RAM_LIMIT - address : 0;
    if (low > length) low = length;
    for (uint32_t i = 0; i < low; ++i)
        ((volatile uint8_t *)(uintptr_t)address)[i] = data[i];
    if (low < length) stage_tail(address + low - PSX_EXE_RAM_LIMIT, data + low, length - low);
}

extern const uint8_t loader_tail_begin[], loader_tail_end[];
typedef struct { uint32_t dest, store, read, xy, wh, pc, gp, sp; } loader_tail_t;
/* Install the copier right after the image and enter it (does not return). */
static void tail_handoff(const psx_exe_t *exe) {
    uint32_t end = exe->load + exe->size, tail = end - PSX_EXE_RAM_LIMIT;
    uint32_t code = (uint32_t)(loader_tail_end - loader_tail_begin);
    uint32_t at = (end + 15U) & ~15U, rows = (tail + TAIL_ROW - 1U) / TAIL_ROW;
    loader_tail_t *params = (loader_tail_t *)(uintptr_t)(at + code);
    if (at + code + sizeof(*params) > PSX_EXE_HIGH_LIMIT + PSX_EXE_TAIL_COPIER_MAX) return;
    for (uint32_t i = 0; i < code; ++i) ((volatile uint8_t *)(uintptr_t)at)[i] = loader_tail_begin[i];
    params->dest = PSX_EXE_RAM_LIMIT;
    params->store = (tail + 3U) / 4U;
    params->read = rows * (TAIL_ROW / 4U);
    params->xy = PSX_EXE_TAIL_VRAM_X;
    params->wh = (TAIL_ROW / 2U) | (rows << 16);
    params->pc = exe->pc; params->gp = exe->gp; params->sp = exe->sp;
    loader_bios_a0(0x44, 0, 0, 0);   /* FlushCache: the copier is new code */
    ((void (*)(const loader_tail_t *))(uintptr_t)at)(params);
}
static void status(const char *message) {
    screen_begin();
    text(84, 108, message, WHITE);
    screen_end();
}
static void fail(const char *message) {
    status(message);
    for (;;) { }
}

void loader_main(const psx_loader_request_t *request) {
    mcfs_t fs;
    mcfs_file_t file;
    loader_handoff_t handoff;
    psx_exe_t exe;
    const char *path = request ? request->path : LOADER_PATH;
    unsigned slot = request ? request->slot : 0;
    int error;

    platform_init();
    gpu_init();
    status("DETECTING MFS1");
    error = mcfs_init(&fs, sio_bus_default(), slot);
    if (error) fail("MFS1 NOT AVAILABLE");
    /* The launcher's speed, or if it is invalid, the standard one. */
    if (request)
        (void)mcfs_set_speed(&fs, request->reload, (sio_block_ack_t)request->read_ack, 1);
    file.handle = 0xff;
    status("OPENING EXECUTABLE");
    error = mcfs_open(&fs, path, MMCE_FS_OPEN_READ, &file);
    if (error == MMCE_FS_RESULT_NOT_FOUND) fail("EXECUTABLE NOT FOUND - RESET");
    if (error) fail("EXECUTABLE OPEN FAILED - RESET");
    error = psx_exe_read_header(&fs, &file, &exe);
    if (error) {
        (void)mcfs_close(&fs, &file);
        fail("INVALID EXECUTABLE - RESET");
    }
    /* Started from a boot card nobody has measured the link: find its speed here. A
       program smaller than one block is read at the standard speed. */
    if (!request && exe.size >= sizeof(buffer)) {
        status("MEASURING CARD SPEED");
        error = link_speed_find(&fs, &file, buffer, check, sizeof(buffer));
        if (error) fail("EXECUTABLE READ FAILED - RESET");
    }
    status("LOADING EXECUTABLE");
    error = psx_exe_load(&fs, &file, &exe, buffer, request ? 0 : check, sizeof(buffer), copy_payload, 0);
    if (error == PSX_EXE_DAMAGED) fail("DAMAGED FILE - COPY IT AGAIN");
    if (error) fail("EXE READ / CLOSE FAILED - RESET");
    status("RESTORING BIOS KERNEL");
    if (loader_bios_restore()) fail("BIOS RESTORE UNSUPPORTED - RESET");
    for (uint32_t i = 0; i < exe.bss_size; ++i)
        ((volatile uint8_t *)(uintptr_t)exe.bss)[i] = 0;
    handoff.pc = exe.pc; handoff.gp = exe.gp; handoff.sp = exe.sp;
    status("STARTING EXECUTABLE");
    if (exe.load + exe.size > PSX_EXE_RAM_LIMIT) {
        tail_handoff(&exe);
        fail("EXE TAIL COPIER DOES NOT FIT - RESET");
    }
    loader_handoff(&handoff);
    fail("EXE HANDOFF FAILED - RESET");
}
