#!/usr/bin/env python3
"""Wrap the high-memory MMCE BOOT.EXE loader as a PS-X EXE."""
import pathlib
import struct
import sys
from loader_layout import LAYOUT

source = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path('build/mmce-loader.bin')
destination = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else pathlib.Path('build/mmce-loader.exe')
raw = source.read_bytes()
size = (len(raw) + 2047) & ~2047
assert size <= LAYOUT['PSX_LOADER_REQUEST_ADDRESS'] - LAYOUT['PSX_LOADER_ADDRESS'], 'Loader body overlaps launch request'
header = bytearray(2048)
header[:8] = b'PS-X EXE'
struct.pack_into('<IIII', header, 0x10, LAYOUT['PSX_LOADER_ADDRESS'], 0, LAYOUT['PSX_LOADER_ADDRESS'], size)
struct.pack_into('<II', header, 0x30, LAYOUT['PSX_LOADER_STACK_POINTER'], 0)
header[0x4c:0x4c + len(b'MMCE BOOT.EXE LOADER')] = b'MMCE BOOT.EXE LOADER'
destination.write_bytes(header + raw + bytes(size - len(raw)))
print(f'Loader {len(raw)} bytes; PS-X EXE {2048 + size} bytes')
