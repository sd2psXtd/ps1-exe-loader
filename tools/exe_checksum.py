#!/usr/bin/env python3
"""Put the checksum of its payload into the header of a PS-X EXE (src/psx_exe.h).

exe_checksum.py FILE.EXE...   The loader then needs to read the file only once.
"""
import pathlib
import struct
import sys

OFFSET, MAGIC = 0x7f0, b'EXE-SUM1'


def add_checksum(exe):
    """The same EXE with the checksum in its header."""
    size = struct.unpack_from('<I', exe, 0x1c)[0]
    if exe[:8] != b'PS-X EXE' or size % 4 or len(exe) < 2048 + size:
        raise ValueError('not a PS-X EXE with a payload of whole words')
    if any(exe[OFFSET:2048]) and exe[OFFSET:OFFSET + 8] != MAGIC:
        raise ValueError('the end of the header is in use')
    a = b = 0
    for word in struct.unpack_from('<%dI' % (size // 4), exe, 2048):
        a = (a + word) & 0xffffffff
        b = (b + a) & 0xffffffff
    return exe[:OFFSET] + MAGIC + struct.pack('<2I', a, b) + exe[2048:]


if __name__ == '__main__':
    for name in sys.argv[1:]:
        path = pathlib.Path(name)
        path.write_bytes(add_checksum(path.read_bytes()))
