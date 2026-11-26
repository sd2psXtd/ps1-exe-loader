#include <stdint.h>

#include "platform.h"
#include "gpu.h"
#include "mmce/mcfs.h"
#include "sio/sio.h"
#include "psx_exe.h"
#include "loader_bios.h"

/* Minimal standalone loader: place the selected PS-X EXE at SD-root BOOT.EXE. */
#define LOADER_PATH "BOOT.EXE"

typedef struct {
    uint32_t pc, gp, sp;
} loader_handoff_t;

extern void loader_handoff(const loader_handoff_t *handoff);

static uint8_t buffer[4096];

static void copy_payload(void *context, uint32_t address,
                         const uint8_t *data, uint32_t length) {
    (void)context;
    for (uint32_t i = 0; i < length; ++i)
        ((volatile uint8_t *)(uintptr_t)address)[i] = data[i];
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
    status("LOADING EXECUTABLE");
    error = psx_exe_load(&fs, &file, &exe, buffer, sizeof(buffer), copy_payload, 0);
    if (error) fail("EXE READ / CLOSE FAILED - RESET");
    status("RESTORING BIOS KERNEL");
    if (loader_bios_restore()) fail("BIOS RESTORE UNSUPPORTED - RESET");
    for (uint32_t i = 0; i < exe.bss_size; ++i)
        ((volatile uint8_t *)(uintptr_t)exe.bss)[i] = 0;
    handoff.pc = exe.pc; handoff.gp = exe.gp; handoff.sp = exe.sp;
    status("STARTING EXECUTABLE");
    loader_handoff(&handoff);
    fail("EXE HANDOFF FAILED - RESET");
}
