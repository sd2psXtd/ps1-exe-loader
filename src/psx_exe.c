#include "psx_exe.h"
#include "link_speed.h"

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Accept user RAM in KUSEG, KSEG0 and KSEG1, without accepting RAM mirrors. */
static uint32_t ram_address(uint32_t address) {
    uint32_t segment = address & 0xe0000000U;
    uint32_t offset = address & 0x1fffffffU;
    if ((segment != 0 && segment != 0x80000000U && segment != 0xa0000000U) ||
        offset < 0x10000U || offset > 0x200000U)
        return 0;
    return 0x80000000U | offset;
}

static int image_range(uint32_t address, uint32_t size, uint32_t limit) {
    return address >= PSX_EXE_RAM_START && address < PSX_EXE_RAM_LIMIT &&
           size <= limit - address;
}

int psx_exe_validate(const uint8_t *header, uint64_t file_size, psx_exe_t *exe) {
    static const char magic[] = "PS-X EXE";
    psx_exe_t parsed;
    uint32_t entry, stack, stack_size;

    if (file_size < PSX_EXE_HEADER_SIZE)
        return PSX_EXE_INVALID;
    for (unsigned i = 0; i < 8; ++i) {
        if (header[i] != (uint8_t)magic[i])
            return PSX_EXE_INVALID;
    }
    /* PS-X EXE has a single contiguous payload; separate data is unsupported. */
    if (le32(header + 0x24))
        return PSX_EXE_INVALID;
    parsed.pc = le32(header + 0x10);
    parsed.gp = le32(header + 0x14);
    parsed.load = ram_address(le32(header + 0x18));
    parsed.size = le32(header + 0x1c);
    parsed.bss_size = le32(header + 0x2c);
    parsed.bss = parsed.bss_size ? ram_address(le32(header + 0x28)) : 0;
    if (parsed.size < 4 || parsed.size > file_size - PSX_EXE_HEADER_SIZE)
        return PSX_EXE_INVALID;
    entry = ram_address(parsed.pc);
    if ((parsed.load & 3U) || (parsed.pc & 3U) ||
        !image_range(parsed.load, parsed.size, PSX_EXE_HIGH_LIMIT) || entry < parsed.load ||
        entry > parsed.load + parsed.size - 4U)
        return PSX_EXE_ADDRESS;
    if (parsed.bss_size &&
        (!image_range(parsed.bss, parsed.bss_size, PSX_EXE_RAM_LIMIT) ||
         (parsed.bss < parsed.load + parsed.size &&
          parsed.load < parsed.bss + parsed.bss_size)))
        return PSX_EXE_ADDRESS;
    stack = le32(header + 0x30);
    stack_size = le32(header + 0x34);
    if (stack_size > UINT32_MAX - stack)
        return PSX_EXE_ADDRESS;
    parsed.sp = stack + stack_size;
    if (!parsed.sp)
        parsed.sp = 0x801ffff0U;
    if ((parsed.sp & 3U) || ram_address(parsed.sp) < PSX_EXE_RAM_START + 16U ||
        (parsed.gp && ((parsed.gp & 3U) || !ram_address(parsed.gp) ||
                       ram_address(parsed.gp) == 0x80200000U)))
        return PSX_EXE_ADDRESS;
    parsed.summed = !(parsed.size & 3U);
    for (unsigned i = 0; i < sizeof(PSX_EXE_SUM_MAGIC) - 1U; ++i)
        if (header[PSX_EXE_SUM_OFFSET + i] != (uint8_t)PSX_EXE_SUM_MAGIC[i])
            parsed.summed = 0;
    parsed.sum[0] = le32(header + PSX_EXE_SUM_OFFSET + 8);
    parsed.sum[1] = le32(header + PSX_EXE_SUM_OFFSET + 12);
    *exe = parsed;
    return 0;
}

int psx_exe_read_header(mcfs_t *fs, mcfs_file_t *file, psx_exe_t *exe) {
    uint8_t header[PSX_EXE_HEADER_SIZE];
    uint64_t file_size;
    uint32_t got = 0;
    int error = mcfs_seek(fs, file, 0, MCFS_SEEK_END);
    if (!error)
        error = mcfs_tell(fs, file, &file_size);
    if (!error && file_size < sizeof(header))
        error = PSX_EXE_INVALID;
    if (!error)
        error = mcfs_seek(fs, file, 0, MCFS_SEEK_SET);
    if (!error) {
        error = mcfs_read(fs, file, header, sizeof(header), &got);
        if (!error && got != sizeof(header))
            error = PSX_EXE_INVALID;
    }
    if (!error)
        error = psx_exe_validate(header, file_size, exe);
    return error;
}

enum read_mode { READ_PLAIN, READ_ONCE, READ_TWICE };

/* The whole payload. PSX_EXE_DAMAGED if it has a checksum that does not match. */
static int load_payload(mcfs_t *fs, mcfs_file_t *file, const psx_exe_t *exe, enum read_mode mode,
                        uint8_t *buffer, uint8_t *check, uint32_t buffer_size,
                        psx_exe_copy_t copy, void *context) {
    uint32_t a = 0, b = 0;

    for (uint32_t offset = 0; offset < exe->size;) {
        uint32_t chunk = exe->size - offset;
        uint32_t got = 0;
        int error;
        if (chunk > buffer_size)
            chunk = buffer_size;
        error = mode == READ_PLAIN ? mcfs_read(fs, file, buffer, chunk, &got)
                                   : link_speed_read(fs, file, buffer, mode == READ_TWICE ? check : 0, chunk, &got);
        if (!error && got != chunk)
            error = PSX_EXE_INVALID;
        if (error)
            return error;
        for (uint32_t i = 0; exe->summed && i < chunk; i += 4U) {
            a += le32(buffer + i);
            b += a;
        }
        copy(context, exe->load + offset, buffer, chunk);
        offset += chunk;
    }
    return exe->summed && (a != exe->sum[0] || b != exe->sum[1]) ? PSX_EXE_DAMAGED : 0;
}

int psx_exe_load(mcfs_t *fs, mcfs_file_t *file, const psx_exe_t *exe,
                 uint8_t *buffer, uint8_t *check, uint32_t buffer_size,
                 psx_exe_copy_t copy, void *context) {
    int error = 0, close_error;

    if (!buffer_size || (buffer_size & 3U) || !copy)
        error = MMCE_FS_ARGUMENT;
    if (!error)
        error = load_payload(fs, file, exe, !check ? READ_PLAIN : exe->summed ? READ_ONCE : READ_TWICE,
                             buffer, check, buffer_size, copy, context);
    if (check && error == PSX_EXE_DAMAGED) {
        /* The link or the file? Reading twice tells. */
        error = mcfs_seek(fs, file, PSX_EXE_HEADER_SIZE, MCFS_SEEK_SET);
        if (!error)
            error = load_payload(fs, file, exe, READ_TWICE, buffer, check, buffer_size, copy, context);
    }
    close_error = mcfs_close(fs, file);
    return error ? error : close_error;
}
