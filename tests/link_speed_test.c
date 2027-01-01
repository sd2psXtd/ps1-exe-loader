/* link_speed.c on a bus whose quality the test decides. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "link_speed.h"

enum { BLOCK = 4096, FILE_SIZE = 20 * BLOCK + 100 };

static uint8_t content[FILE_SIZE];
static mcfs_t fs;
static mcfs_file_t file;
static uint32_t position, clean_from, lossy_from;
static unsigned fast_reads, slow_reads, aborts, seeks, disturb_at, disturb_kind, busy_aborts;
static int stuck;      /* a failed read was not followed by an abort yet */
static int device;     /* the device answers every read with this */

static void reset(uint32_t clean, uint32_t lossy) {
    for (uint32_t i = 0; i < FILE_SIZE; ++i) content[i] = (uint8_t)(i * 31 + (i >> 8));
    clean_from = clean; lossy_from = lossy;
    position = 2048;
    fast_reads = slow_reads = aborts = seeks = disturb_at = disturb_kind = busy_aborts = 0;
    stuck = device = 0;
    fs.reload = LINK_SPEED_STANDARD;
}

int mcfs_set_speed(mcfs_t *f, uint16_t reload, sio_block_ack_t ack, int fallback) {
    assert(f == &fs && reload >= 2 && reload <= 0x88 && !(reload & 1));
    /* A rate that is being judged must not be changed behind our back. */
    assert(reload == 0x88 ? ack == SIO_BLOCK_ACK_EACH && fallback : ack == SIO_BLOCK_ACK_LAST && !fallback);
    fs.reload = reload;
    return 0;
}

int mcfs_tell(mcfs_t *f, mcfs_file_t *h, uint64_t *out) {
    assert(f == &fs && h == &file && !stuck);
    *out = position;
    return 0;
}

int mcfs_seek(mcfs_t *f, mcfs_file_t *h, int64_t offset, unsigned origin) {
    assert(f == &fs && h == &file && !stuck && origin == MCFS_SEEK_SET);
    position = (uint32_t)offset;
    ++seeks;
    return 0;
}

int mmce_fs_abort(const sio_bus_t *bus, unsigned slot) {
    (void)bus; (void)slot;
    ++aborts;
    if (busy_aborts) { --busy_aborts; return MMCE_FS_TRANSPORT; }
    stuck = 0;
    return 0;
}

int mcfs_read(mcfs_t *f, mcfs_file_t *h, void *out, uint32_t length, uint32_t *received) {
    uint32_t n = FILE_SIZE - position < length ? FILE_SIZE - position : length;
    unsigned kind = 0;

    assert(f == &fs && h == &file && !stuck);
    *received = 0;
    if (device) return device;
    if (fs.reload < 0x88) {
        ++fast_reads;
        if (fs.reload < lossy_from) kind = 2;
        else if (fs.reload < clean_from) kind = 1;
        else if (disturb_at && fast_reads == disturb_at) kind = disturb_kind;
    } else {
        ++slow_reads;
    }
    memcpy(out, content + position, n);
    if (kind == 2) {                    /* bytes got lost */
        stuck = 1;
        position += n / 2;
        return MMCE_FS_TRANSPORT;
    }
    if (kind == 1) ((uint8_t *)out)[(fast_reads * 997U) % n] ^= 0x10;   /* a wrong bit nobody reports */
    position += n;
    *received = n;
    return n < length ? MMCE_FS_RESULT_EOF : 0;
}

static uint8_t block[BLOCK], check[BLOCK], loaded[FILE_SIZE];

static void load_all(void) {
    uint32_t at = position, got;
    while (at < FILE_SIZE) {
        uint32_t n = FILE_SIZE - at < BLOCK ? FILE_SIZE - at : BLOCK;
        assert(link_speed_read(&fs, &file, block, check, n, &got) == 0 && got == n);
        memcpy(loaded + at, block, n);
        at += n;
        assert(position == at);
    }
    assert(!memcmp(loaded + 2048, content + 2048, FILE_SIZE - 2048));
}

static uint32_t find(void) {
    assert(link_speed_find(&fs, &file, block, check, BLOCK) == 0);
    assert(position == 2048);
    return fs.reload;
}

int main(void) {
    /* A clean bus: the fastest rate, every block twice, nothing slow but the reference. */
    reset(0, 0);
    assert(find() == LINK_SPEED_FASTEST);
    load_all();
    assert(slow_reads == 1 && fast_reads == LINK_SPEED_TRIALS + 2 * 20 && aborts == 0);

    /* Every quality of bus: the first step that is clean, and the right bytes. */
    for (uint32_t clean = 0; clean <= 0x88; clean += 2)
        for (uint32_t lossy = 0; lossy <= clean; lossy += 2) {
            uint32_t rate;
            reset(clean, lossy);
            rate = find();
            assert(rate >= clean && (rate == 0x88 || rate <= clean + clean / 8 + 2 || rate == LINK_SPEED_FASTEST));
            load_all();
            assert(fs.reload == rate);
        }

    /* One disturbance while loading, a wrong bit or a lost byte, in the first or the second
       read: that block again, one step slower. */
    for (unsigned kind = 1; kind <= 2; ++kind)
        for (unsigned at = 1; at <= 2; ++at) {
            reset(0, 0);
            find();
            disturb_at = fast_reads + 6 + at; disturb_kind = kind;
            load_all();
            assert(fs.reload == 0x0a && aborts == (kind == 2));
        }

    /* The bus gets worse after the measurement, up to no fast rate at all. */
    for (uint32_t clean = 0x0a; clean <= 0x88; clean += 2)
        for (unsigned lossy = 0; lossy <= 1; ++lossy) {
            reset(0, 0);
            find();
            clean_from = clean; lossy_from = lossy ? clean : 0;
            load_all();
            assert(fs.reload >= clean);
        }

    /* Once only: lost bytes are still read again, a wrong bit is the caller's business. */
    for (unsigned kind = 1; kind <= 2; ++kind) {
        uint32_t got;
        reset(0, 0);
        find();
        disturb_at = fast_reads + 1; disturb_kind = kind;
        unsigned before = fast_reads;
        assert(link_speed_read(&fs, &file, block, NULL, BLOCK, &got) == 0 && got == BLOCK);
        assert(fast_reads - before == kind && position == 2048 + BLOCK);
        assert(!memcmp(block, content + 2048, BLOCK) == (kind == 2));
    }

    /* A device that needs some time after a lost byte. */
    reset(0x10, 0x10);
    busy_aborts = 3;
    assert(find() >= 0x10);
    load_all();

    /* What the device itself refuses is no matter of speed. */
    reset(0, 0);
    device = MMCE_FS_RESULT_IO_ERROR;
    assert(link_speed_find(&fs, &file, block, check, BLOCK) == MMCE_FS_RESULT_IO_ERROR);
    device = 0; find(); device = MMCE_FS_RESULT_IO_ERROR;
    uint32_t got;
    assert(link_speed_read(&fs, &file, block, check, BLOCK, &got) == MMCE_FS_RESULT_IO_ERROR);
    assert(fs.reload == LINK_SPEED_FASTEST);

    puts("link speed: measuring, checked reading and stepping down passed");
    return 0;
}
