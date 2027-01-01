#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "psx_exe.h"
#include "link_speed.h"

static uint8_t image[PSX_EXE_HEADER_SIZE + 8201];
static uint8_t loaded[8201];
static uint64_t actual_size;
static uint32_t position, copied;
static unsigned reads, closes, once, twice, wrong_bit;
static int read_error, close_error, short_read;
static mcfs_t fs;
static mcfs_file_t file;

static void put32(unsigned offset, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i)
        image[offset + i] = (uint8_t)(value >> (i * 8));
}

static void reset(void) {
    memset(image, 0, sizeof(image));
    memset(loaded, 0, sizeof(loaded));
    memcpy(image, "PS-X EXE", 8);
    put32(0x10, 0x80010000);
    put32(0x18, 0x80010000);
    put32(0x1c, sizeof(loaded));
    for (unsigned i = 0; i < sizeof(loaded); ++i)
        image[PSX_EXE_HEADER_SIZE + i] = (uint8_t)(i * 17);
    actual_size = sizeof(image);
    position = copied = reads = closes = once = twice = wrong_bit = 0;
    read_error = close_error = short_read = 0;
    file.handle = 1;
}

int mcfs_seek(mcfs_t *context, mcfs_file_t *handle, int64_t offset, unsigned origin) {
    assert(context == &fs && handle == &file && handle->handle == 1 && (offset == 0 || offset == PSX_EXE_HEADER_SIZE));
    assert(origin == MCFS_SEEK_END || origin == MCFS_SEEK_SET);
    position = origin == MCFS_SEEK_END ? (uint32_t)actual_size : (uint32_t)offset;
    if (offset) copied = 0;   /* from the start again */
    return 0;
}

int mcfs_tell(mcfs_t *context, mcfs_file_t *handle, uint64_t *out) {
    assert(context == &fs && handle == &file);
    *out = actual_size;
    return 0;
}

int mcfs_read(mcfs_t *context, mcfs_file_t *handle, void *out,
              uint32_t length, uint32_t *received) {
    assert(context == &fs && handle == &file && handle->handle == 1);
    assert(position + length <= sizeof(image));
    ++reads;
    *received = short_read ? length - 1 : length;
    memcpy(out, image + position, *received);
    position += *received;
    return read_error;
}

int mcfs_close(mcfs_t *context, mcfs_file_t *handle) {
    assert(context == &fs && handle == &file && handle->handle == 1);
    ++closes;
    if (close_error >= 0)
        handle->handle = 0xff;
    return close_error;
}

static void copy(void *context, uint32_t address, const uint8_t *data, uint32_t size) {
    assert(context == loaded && closes == 0 && address == 0x80010000 + copied);
    assert(copied + size <= sizeof(loaded));
    memcpy(loaded + copied, data, size);
    copied += size;
}

/* link_speed.c has its own test. */
int link_speed_read(mcfs_t *context, mcfs_file_t *handle, uint8_t *data, uint8_t *check,
                    uint32_t length, uint32_t *received) {
    if (check) ++twice; else ++once;
    int error = mcfs_read(context, handle, data, length, received);
    if (wrong_bit && !check) { data[wrong_bit % length] ^= 4; wrong_bit = 0; }
    return error;
}

static int validate(void) {
    psx_exe_t exe;
    return psx_exe_validate(image, actual_size, &exe);
}

static void test_headers(void) {
    psx_exe_t exe;
    reset();
    assert(psx_exe_validate(image, actual_size, &exe) == 0);
    assert(exe.sp == 0x801ffff0 && exe.load == 0x80010000 && exe.size == sizeof(loaded));
    image[0] = 'X';
    assert(validate() == PSX_EXE_INVALID);
    reset(); actual_size = 2047;
    assert(validate() == PSX_EXE_INVALID);
    reset(); --actual_size;
    assert(validate() == PSX_EXE_INVALID);
    reset(); put32(0x1c, 0);
    assert(validate() == PSX_EXE_INVALID);
    reset(); put32(0x24, 4);
    assert(validate() == PSX_EXE_INVALID);

    const uint32_t bad_loads[] = {0x80000000, 0x80010001, PSX_LOADER_ADDRESS,
                                  0x801ffffc, 0xbf801000, 0x80210000, 0x20010000};
    for (unsigned i = 0; i < sizeof(bad_loads) / sizeof(bad_loads[0]); ++i) {
        reset(); put32(0x18, bad_loads[i]); put32(0x10, bad_loads[i]);
        assert(validate() == PSX_EXE_ADDRESS);
    }
    reset(); put32(0x18, PSX_EXE_RAM_LIMIT - 4); put32(0x10, PSX_EXE_RAM_LIMIT - 4); put32(0x1c, 4);
    assert(validate() == 0); /* Ends at the loader: no staged tail. */
    put32(0x1c, PSX_EXE_HIGH_LIMIT - PSX_EXE_RAM_LIMIT + 4);
    actual_size = PSX_EXE_HEADER_SIZE + PSX_EXE_HIGH_LIMIT - PSX_EXE_RAM_LIMIT + 4;
    assert(validate() == 0); /* Exact staged upper boundary is legal. */
    put32(0x1c, PSX_EXE_HIGH_LIMIT - PSX_EXE_RAM_LIMIT + 5);
    actual_size = PSX_EXE_HEADER_SIZE + PSX_EXE_HIGH_LIMIT - PSX_EXE_RAM_LIMIT + 5;
    assert(validate() == PSX_EXE_ADDRESS);
    reset(); put32(0x10, 0x80010002);
    assert(validate() == PSX_EXE_ADDRESS);
    reset(); put32(0x10, 0x80012008); /* Entry has only one declared byte left. */
    assert(validate() == PSX_EXE_ADDRESS);
    reset(); put32(0x10, 0x80020000);
    assert(validate() == PSX_EXE_ADDRESS);

    reset(); put32(0x30, 0xfffffff0); put32(0x34, 0x100);
    assert(validate() == PSX_EXE_ADDRESS);
    reset(); put32(0x30, 0x80200004);
    assert(validate() == PSX_EXE_ADDRESS);
    reset(); put32(0x30, 0x80200000);
    assert(validate() == 0);
    reset(); put32(0x14, 0xbf801000);
    assert(validate() == PSX_EXE_ADDRESS);
    reset(); put32(0x14, 0x80200000);
    assert(validate() == PSX_EXE_ADDRESS);

    reset(); put32(0x28, 0x80014000); put32(0x2c, 1024);
    assert(psx_exe_validate(image, actual_size, &exe) == 0 && exe.bss_size == 1024);
    put32(0x28, 0x80011000);
    assert(validate() == PSX_EXE_ADDRESS); /* BSS must not erase payload. */
    put32(0x28, PSX_EXE_RAM_LIMIT - 4);
    assert(validate() == PSX_EXE_ADDRESS);
    put32(0x28, 0xfffffff0); put32(0x2c, 0xfffffff0);
    assert(validate() == PSX_EXE_ADDRESS);

    reset(); put32(0x18, 0x00010000); put32(0x10, 0xa0010000);
    put32(0x14, 0x00012000); put32(0x30, 0xa01ff000); put32(0x34, 0x1000);
    assert(psx_exe_validate(image, actual_size, &exe) == 0);
    assert(exe.load == 0x80010000 && exe.pc == 0xa0010000 && exe.sp == 0xa0200000);

    /* The imbNES port's 1.63 MiB body must fit despite overlapping MCTest. */
    reset(); put32(0x18, 0x80024000); put32(0x10, 0x80024000); put32(0x1c, 1710080);
    actual_size = PSX_EXE_HEADER_SIZE + 1710080;
    assert(validate() == 0);
    put32(0x1c, PSX_EXE_HIGH_LIMIT - 0x80024000 + 1);
    actual_size = PSX_EXE_HEADER_SIZE + PSX_EXE_HIGH_LIMIT - 0x80024000 + 1;
    assert(validate() == PSX_EXE_ADDRESS);

    /* YAREXE Net Yaroze build (Terra Incognita): 0x80010000 + 0x1ea000, ends
     * at 0x801fa000 above the loader; the tail is staged. Its 8 MiB variants
     * (end above 0x80200000) stay refused. */
    reset(); put32(0x18, 0x80010000); put32(0x10, 0x8011d0a0); put32(0x1c, 0x1ea000);
    put32(0x30, 0x801fff00);
    actual_size = PSX_EXE_HEADER_SIZE + 0x1ea000;
    assert(validate() == 0);
    put32(0x1c, 0x1f0000 + 0x10000);
    actual_size = PSX_EXE_HEADER_SIZE + 0x200000;
    assert(validate() == PSX_EXE_ADDRESS);
    /* BSS stays below the loader (it is cleared before the handoff). */
    reset(); put32(0x28, PSX_EXE_RAM_LIMIT); put32(0x2c, 16);
    assert(validate() == PSX_EXE_ADDRESS);

    /* Official Unirom 8.0.K PS-X EXE headers (B and R), inspected from the
     * release ZIP. R ends at 0x801f1000: its last 4 KiB used to hit our loader. */
    const uint32_t unirom_loads[] = {0x801b0000, 0x801d0000};
    for (unsigned i = 0; i < 2; ++i) {
        reset(); put32(0x18, unirom_loads[i]); put32(0x10, unirom_loads[i]);
        put32(0x1c, 0x21000); actual_size = PSX_EXE_HEADER_SIZE + 0x21000;
        assert(psx_exe_validate(image, actual_size, &exe) == 0);
        assert(exe.load == unirom_loads[i] && exe.pc == unirom_loads[i]);
        assert(exe.size == 0x21000 && exe.sp == 0x801ffff0);
    }
    put32(0x1c, 0x21001); ++actual_size;
    assert(validate() == 0); /* One byte past the loader: staged tail. */
    put32(0x1c, 0x21000); --actual_size;
    put32(0x28, PSX_LOADER_ADDRESS); put32(0x2c, 4);
    assert(validate() == PSX_EXE_ADDRESS); /* Declared BSS cannot hit loader. */
    put32(0x18, 0xa01d0000); put32(0x10, 0xa01d0000); put32(0x2c, 0);
    assert(psx_exe_validate(image, actual_size, &exe) == 0);
    assert(exe.load == 0x801d0000 && exe.pc == 0xa01d0000);
}

static void test_io(void) {
    uint8_t buffer[4096];
    psx_exe_t exe;
    reset();
    assert(psx_exe_read_header(&fs, &file, &exe) == 0);
    assert(position == PSX_EXE_HEADER_SIZE && reads == 1);
    assert(psx_exe_load(&fs, &file, &exe, buffer, 0, sizeof(buffer), copy, loaded) == 0);
    assert(copied == sizeof(loaded) && closes == 1 && file.handle == 0xff && reads == 4);
    assert(memcmp(loaded, image + PSX_EXE_HEADER_SIZE, sizeof(loaded)) == 0);

    /* With a second buffer every block goes through the checked read. */
    uint8_t second[sizeof(buffer)];
    assert(!once && !twice);
    reset(); assert(psx_exe_read_header(&fs, &file, &exe) == 0);
    assert(psx_exe_load(&fs, &file, &exe, buffer, second, sizeof(buffer), copy, loaded) == 0);
    assert(twice == 3 && !once && copied == sizeof(loaded) && closes == 1);

    reset(); short_read = 1;
    assert(psx_exe_read_header(&fs, &file, &exe) == PSX_EXE_INVALID);
    assert(copied == 0);
    reset(); image[0] = 0;
    assert(psx_exe_read_header(&fs, &file, &exe) == PSX_EXE_INVALID && reads == 1);
    reset(); actual_size = 10;
    assert(psx_exe_read_header(&fs, &file, &exe) == PSX_EXE_INVALID && reads == 0);

    reset(); assert(psx_exe_read_header(&fs, &file, &exe) == 0);
    short_read = 1;
    assert(psx_exe_load(&fs, &file, &exe, buffer, 0, sizeof(buffer), copy, loaded) == PSX_EXE_INVALID);
    assert(copied == 0 && closes == 1);
    reset(); assert(psx_exe_read_header(&fs, &file, &exe) == 0);
    read_error = MMCE_FS_TRANSPORT;
    assert(psx_exe_load(&fs, &file, &exe, buffer, 0, sizeof(buffer), copy, loaded) == read_error);
    assert(copied == 0 && closes == 1);
    reset(); assert(psx_exe_read_header(&fs, &file, &exe) == 0);
    close_error = MMCE_FS_RESULT_IO_ERROR;
    assert(psx_exe_load(&fs, &file, &exe, buffer, 0, sizeof(buffer), copy, loaded) == close_error);
    assert(copied == sizeof(loaded) && closes == 1);
    reset(); assert(psx_exe_read_header(&fs, &file, &exe) == 0);
    close_error = MMCE_FS_TRANSPORT;
    assert(psx_exe_load(&fs, &file, &exe, buffer, 0, sizeof(buffer), copy, loaded) == close_error);
    assert(file.handle == 1 && closes == 1);
}

/* a += word, b += a: what tools/exe_checksum.py writes. */
static void put_sum(void) {
    uint32_t a = 0, b = 0, size = sizeof(loaded) - 1;   /* whole words */
    put32(0x1c, size);
    for (uint32_t i = 0; i < size; i += 4) {
        const uint8_t *p = image + PSX_EXE_HEADER_SIZE + i;
        a += p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
        b += a;
    }
    memcpy(image + PSX_EXE_SUM_OFFSET, PSX_EXE_SUM_MAGIC, 8);
    put32(PSX_EXE_SUM_OFFSET + 8, a);
    put32(PSX_EXE_SUM_OFFSET + 12, b);
}

static void test_checksum(void) {
    uint8_t buffer[4096], second[4096];
    psx_exe_t exe;

    reset(); assert(psx_exe_read_header(&fs, &file, &exe) == 0 && !exe.summed);
    /* Right at the first go: read once. */
    reset(); put_sum();
    assert(psx_exe_read_header(&fs, &file, &exe) == 0 && exe.summed);
    assert(psx_exe_load(&fs, &file, &exe, buffer, second, sizeof(buffer), copy, loaded) == 0);
    assert(once == 3 && !twice && copied == exe.size && closes == 1);
    assert(!memcmp(loaded, image + PSX_EXE_HEADER_SIZE, exe.size));
    /* Any wrong bit: all of it again, carefully. */
    for (unsigned bit = 1; bit < 4096; bit += 5) {
        reset(); put_sum();
        assert(psx_exe_read_header(&fs, &file, &exe) == 0);
        wrong_bit = bit;
        assert(psx_exe_load(&fs, &file, &exe, buffer, second, sizeof(buffer), copy, loaded) == 0);
        assert(once == 3 && twice == 3 && copied == exe.size && closes == 1);
        assert(!memcmp(loaded, image + PSX_EXE_HEADER_SIZE, exe.size));
    }
    /* The file itself is wrong. */
    reset(); put_sum(); image[PSX_EXE_HEADER_SIZE + 5000] ^= 1;
    assert(psx_exe_read_header(&fs, &file, &exe) == 0);
    assert(psx_exe_load(&fs, &file, &exe, buffer, second, sizeof(buffer), copy, loaded) == PSX_EXE_DAMAGED);
    assert(once == 3 && twice == 3 && closes == 1);
    /* Started by a program that knows the link: as before, but a damaged file is noticed. */
    reset(); put_sum(); assert(psx_exe_read_header(&fs, &file, &exe) == 0);
    assert(psx_exe_load(&fs, &file, &exe, buffer, 0, sizeof(buffer), copy, loaded) == 0 && !once && !twice);
    /* Not whole words: the checksum is not for this file. */
    reset(); put_sum(); put32(0x1c, sizeof(loaded));
    assert(psx_exe_read_header(&fs, &file, &exe) == 0 && !exe.summed);
}

int main(void) {
    test_headers();
    test_checksum();
    test_io();
    puts("PS-X EXE validation and checked payload/close tests passed");
    return 0;
}
