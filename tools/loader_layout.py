"""Read the authoritative loader layout; emit GNU ld absolute constants."""
from pathlib import Path
import re
import sys

HEADER = Path(__file__).resolve().parents[1] / 'src/loader_layout.h'
definitions = dict(re.findall(r'^#define (PSX_\w+) (\w+)\s*$',
                              HEADER.read_text(), re.MULTILINE))


def value(name):
    token = definitions[name]
    return int(token, 0) if token.startswith('0x') else value(token)


LAYOUT = {name: value(name) for name in definitions}
assert LAYOUT['PSX_EXE_RAM_START'] < LAYOUT['PSX_BOOTSTRAP_ADDRESS']
assert LAYOUT['PSX_BOOTSTRAP_ADDRESS'] < LAYOUT['PSX_BOOTSTRAP_LIMIT'] <= LAYOUT['PSX_LOADER_ADDRESS']
assert LAYOUT['PSX_EXE_RAM_LIMIT'] == LAYOUT['PSX_LOADER_ADDRESS']
assert LAYOUT['PSX_LOADER_CHAIN_ENTRY'] == LAYOUT['PSX_LOADER_ADDRESS'] + 8
assert LAYOUT['PSX_LOADER_ADDRESS'] < LAYOUT['PSX_LOADER_REQUEST_ADDRESS']
assert LAYOUT['PSX_LOADER_REQUEST_ADDRESS'] < LAYOUT['PSX_LOADER_REQUEST_LIMIT']
assert LAYOUT['PSX_LOADER_REQUEST_LIMIT'] == LAYOUT['PSX_LOADER_STACK_BOTTOM']
assert LAYOUT['PSX_LOADER_STACK_BOTTOM'] < LAYOUT['PSX_LOADER_STACK_POINTER'] < LAYOUT['PSX_LOADER_STACK_TOP']
assert LAYOUT['PSX_LOADER_STACK_POINTER'] % 8 == 0
assert LAYOUT['PSX_EXE_RAM_LIMIT'] < LAYOUT['PSX_EXE_HIGH_LIMIT']
assert LAYOUT['PSX_EXE_HIGH_LIMIT'] + LAYOUT['PSX_EXE_TAIL_COPIER_MAX'] + 0x1000 <= LAYOUT['PSX_LOADER_STACK_POINTER']
assert LAYOUT['PSX_EXE_HIGH_LIMIT'] - LAYOUT['PSX_EXE_RAM_LIMIT'] <= 512 * 1024   # VRAM rows 0..511


def write_ld(path):
    Path(path).write_text('/* Generated from src/loader_layout.h. */\n' + ''.join(
        f'{name} = 0x{number:08x};\n' for name, number in LAYOUT.items()))


if __name__ == '__main__':
    write_ld(sys.argv[1])
