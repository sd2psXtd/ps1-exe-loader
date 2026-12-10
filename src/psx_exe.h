#pragma once

#include <stdint.h>
#include "mmce/mcfs.h"
#include "loader_layout.h"

enum {
    PSX_EXE_HEADER_SIZE = 2048,
    /* Returned alongside mcfs/mmce_fs errors, so kept clear of their range. */
    PSX_EXE_INVALID = -32,
    PSX_EXE_ADDRESS = -33,
};

typedef struct {
    uint32_t pc, gp, sp;
    uint32_t load, size, bss, bss_size;
} psx_exe_t;

/* Written by psx_launch() for the loader: what to load, and the payload
 * speed of the launcher's mcfs context (mcfs_set_speed()). */
typedef struct {
    unsigned slot;
    uint16_t reload;
    uint8_t read_ack;
    char path[MCFS_NAME_MAX];
} psx_loader_request_t;

_Static_assert(sizeof(psx_loader_request_t) <=
               PSX_LOADER_REQUEST_LIMIT - PSX_LOADER_REQUEST_ADDRESS,
               "Loader request overlaps the loader stack");

/* Load/BSS addresses are normalized to cached RAM; entry/GP/SP retain aliases.
 * The image starts below PSX_EXE_RAM_LIMIT and may end up to PSX_EXE_HIGH_LIMIT
 * (the part above PSX_EXE_RAM_LIMIT is staged by the loader); BSS stays below
 * PSX_EXE_RAM_LIMIT. */
int psx_exe_validate(const uint8_t *header, uint64_t file_size, psx_exe_t *exe);
int psx_exe_read_header(mcfs_t *fs, mcfs_file_t *file, psx_exe_t *exe);
typedef void (*psx_exe_copy_t)(void *context, uint32_t address,
                               const uint8_t *data, uint32_t size);
/* Consumes the positioned payload and closes the file on success or failure. */
int psx_exe_load(mcfs_t *fs, mcfs_file_t *file, const psx_exe_t *exe,
                 uint8_t *buffer, uint32_t buffer_size,
                 psx_exe_copy_t copy, void *context);
