#include "link_speed.h"

static int equal(const uint8_t *a, const uint8_t *b, uint32_t size) {
    while (size--)
        if (*a++ != *b++) return 0;
    return 1;
}

/* Without the fallback of mcfs: it would hide which rate a block was read at. */
static int use_rate(mcfs_t *fs, uint32_t reload) {
    if (reload >= LINK_SPEED_STANDARD)
        return mcfs_set_speed(fs, LINK_SPEED_STANDARD, SIO_BLOCK_ACK_EACH, 1);
    return mcfs_set_speed(fs, (uint16_t)reload, SIO_BLOCK_ACK_LAST, 0);
}

/* Every even rate where they are fast (consoles were seen to fail at 0x10 and be clean
 * at 0x12), steps of an eighth where they are slow. */
static uint32_t slower(uint32_t reload) {
    uint32_t step = (reload / 8U) & ~1U;
    return reload + (step < 2U ? 2U : step);
}

/* Back to a position after a read, whatever state a failed one left the device in.
 * One abort waits for half a second; an SD card that tidies up can take longer. */
static int go_back(mcfs_t *fs, mcfs_file_t *file, uint64_t start, int failed) {
    int error = failed;
    for (unsigned tries = 0; error && tries < 10; ++tries) error = mmce_fs_abort(fs->bus, fs->slot);
    return error ? error : mcfs_seek(fs, file, (int64_t)start, MCFS_SEEK_SET);
}

/* Only these two come from the link. Anything else is the device's answer. */
static int link_error(int error) {
    return error == MMCE_FS_TRANSPORT || error == MMCE_FS_REPLY;
}

int link_speed_find(mcfs_t *fs, mcfs_file_t *file, uint8_t *block, uint8_t *check,
                    uint32_t size) {
    uint64_t start;
    uint32_t got = 0;
    int error = use_rate(fs, LINK_SPEED_STANDARD);

    if (!error) error = mcfs_tell(fs, file, &start);
    if (!error) error = mcfs_read(fs, file, block, size, &got);
    if (!error && got != size) error = MMCE_FS_RESULT_EOF;
    if (!error) error = go_back(fs, file, start, 0);
    for (uint32_t rate = LINK_SPEED_FASTEST; !error && rate < LINK_SPEED_STANDARD; rate = slower(rate)) {
        unsigned good = 0;
        error = use_rate(fs, rate);
        while (!error && good < LINK_SPEED_TRIALS) {
            int failed = mcfs_read(fs, file, check, size, &got);
            if (failed && !link_error(failed)) return failed;
            error = go_back(fs, file, start, failed);
            if (failed || got != size || !equal(block, check, size)) break;
            ++good;
        }
        if (!error && good == LINK_SPEED_TRIALS) return 0;
    }
    return error ? error : use_rate(fs, LINK_SPEED_STANDARD);
}

int link_speed_read(mcfs_t *fs, mcfs_file_t *file, uint8_t *data, uint8_t *check,
                    uint32_t length, uint32_t *received) {
    uint64_t start;
    int error = mcfs_tell(fs, file, &start);

    while (!error && fs->reload < LINK_SPEED_STANDARD) {
        uint32_t again = 0;
        int failed = mcfs_read(fs, file, data, length, received);
        if (!failed && !check) return 0;
        if (!failed) {
            error = go_back(fs, file, start, 0);
            if (error) break;
            failed = mcfs_read(fs, file, check, length, &again);
        }
        if (failed && !link_error(failed)) return failed;
        if (!failed && again == *received && equal(data, check, again)) return 0;
        error = go_back(fs, file, start, failed);
        if (!error) error = use_rate(fs, slower(fs->reload));
    }
    return error ? error : mcfs_read(fs, file, data, length, received);
}
