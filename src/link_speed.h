#pragma once

#include <stdint.h>
#include "mmce/mcfs.h"

/* Reading over a link that nobody has measured yet, as when the loader is
 * started from a boot card. How fast it can go depends on the console and on
 * what else hangs on the bus: a wired controller needs a slower rate than a
 * wireless receiver. MMCE FS payloads have no checksum, so a wrong bit only
 * shows by comparing.
 *
 * The rates go from LINK_SPEED_FASTEST to LINK_SPEED_STANDARD, which is the
 * rate of the BIOS and needs no check. */
enum {
    LINK_SPEED_FASTEST = 0x08,
    LINK_SPEED_STANDARD = 0x88,
    /* Times a rate must read the first block correctly before it is used. */
    LINK_SPEED_TRIALS = 4,
};

/* Find the fastest rate that reads the next size bytes of the file correctly,
 * and leave fs at it. The file position is the same afterwards. block and check
 * hold size bytes each; a file that ends earlier is an error. */
int link_speed_find(mcfs_t *fs, mcfs_file_t *file, uint8_t *block, uint8_t *check,
                    uint32_t size);

/* mcfs_read() that reads twice and compares. If the two differ or one fails, the
 * rate goes down a step, for the rest of the file too, and the block is read again.
 * Without check (NULL) it reads once, for data that is checked in another way. */
int link_speed_read(mcfs_t *fs, mcfs_file_t *file, uint8_t *data, uint8_t *check,
                    uint32_t length, uint32_t *received);
