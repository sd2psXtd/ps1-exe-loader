#pragma once

#include <stdint.h>
#include "mmce/mcfs.h"
#include "loader_layout.h"

enum {
    PSX_EXE_HEADER_SIZE = 2048,
    /* Returned alongside mcfs/mmce_fs errors, so kept clear of their range. */
    PSX_EXE_INVALID = -32,
    PSX_EXE_ADDRESS = -33,
    PSX_EXE_DAMAGED = -34,      /* The file does not match its own checksum. */
};

/* Optional checksum of the payload, in the unused part of the header
 * (tools/exe_checksum.py puts it there): the text, then two words a and b with
 * a += word, b += a over all words of the payload, both from 0. With it the loader
 * reads an EXE once instead of twice, and notices a file that was copied badly. */
#define PSX_EXE_SUM_OFFSET 0x7f0
#define PSX_EXE_SUM_MAGIC "EXE-SUM1"

typedef struct {
    uint32_t pc, gp, sp;
    uint32_t load, size, bss, bss_size;
    uint32_t summed, sum[2];   /* summed: 1 if the header has a checksum */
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
/* Consumes the positioned payload and closes the file on success or failure.
 * check: NULL, or a second buffer of the same size. Then nothing is taken on trust:
 * a payload with a checksum is read once and, if that does not match, again; then,
 * and always without a checksum, every block is read twice (link_speed_read()). */
int psx_exe_load(mcfs_t *fs, mcfs_file_t *file, const psx_exe_t *exe,
                 uint8_t *buffer, uint8_t *check, uint32_t buffer_size,
                 psx_exe_copy_t copy, void *context);
