#!/usr/bin/env python3
"""Embed the resolved high-RAM loader image as read-only application data."""
from pathlib import Path
import sys

source, destination = map(Path, sys.argv[1:])
raw = source.read_bytes()
assert 0 < len(raw) <= 0x8000, "Loader overlaps launch request / stack"
# Absolute path works in both Make and out-of-tree CMake builds.
name = source.resolve().as_posix().replace('"', '\\"')
destination.write_text(f'''.section .rodata.app_loader,"a",@progbits
.balign 4
.globl app_loader_begin, app_loader_end
app_loader_begin:
.incbin "{name}"
app_loader_end:
.section .note.GNU-stack,"",@progbits
''')
