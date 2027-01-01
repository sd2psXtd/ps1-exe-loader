# PS1 executable loader

Standalone, high-memory PS-X EXE loader using only `ps1-mmce`. Includes PS-X
header/range validation, standalone `BOOT.EXE` boot, chain launch, BIOS kernel
restoration, dual-entry assembly and the authoritative memory-layout contract.

Requires [ps1-mmce](https://github.com/sd2psXtd/ps1-mmce) **1.x (1.0.0 or
newer)** as a sibling checkout (`../ps1-mmce`, or `SDK_ROOT`); CMake and the
Makefile check the version.

Cross build: `make SDK_ROOT=../ps1-mmce` with the `mipsel-linux-gnu-` toolchain,
or configure CMake using `cmake/ps1-toolchain.cmake`.
Host checks: `cmake -S . -B build/host && cmake --build build/host && ctest --test-dir build/host`.
Docker (as CI does), from the parent directory of both checkouts:
`docker build -t ps1-exe-loader-builder ps1-exe-loader && docker run --rm -v "$PWD:/work" ps1-exe-loader-builder`.

Applications add this directory with CMake, link `psx_exe`, and call
`psx_embed_loader(target)` to embed the loader and include the launch API.
`psx_launch(fs, path, slot, callback, context)` checks the header and checked close
before installing the reserved loader and transferring control. Success does
not return. A failed validation returns its error. The callback is optional.
The bus must be initialized and exclusively owned by the caller. The loader
reads at the payload speed of `fs` (`mcfs_set_speed()`), with automatic
fallback.

Started without a launcher (from a boot card), nobody has measured the link yet, and
what it can do differs: a wired controller disturbs it more than a wireless receiver.
So the loader reads the first 4 KiB at the standard rate, tries the faster ones on
them, and takes the fastest that is right four times (`src/link_speed.h`). MMCE FS
payloads have no checksum. Therefore every block is read twice; if the two differ or
one fails, the rate goes down a step and the block is read again, in the end at the
standard rate. `python3 tools/exe_checksum.py BOOT.EXE` puts a checksum into
the unused end of the EXE header. The loader then reads the file once, twice only if the
checksum does not match, and reports a damaged file.

Images start at or above `0x80010000` and below the loader (`0x801f1000`), and may
end up to `PSX_EXE_HIGH_LIMIT` (`0x801fe000`), as YAREXE builds of Net Yaroze
programs do (plain `.exe` files; the file name does not matter). The part at or above the loader is staged in VRAM
(x >= 512, outside the loader's framebuffers) while loading; after the BIOS
restore a small position-independent copier (`src/loader_tail.S`) placed right
after the image reads it back over the loader and enters the program through
FlushCache. BSS must stay below the loader.

The small polling GPU renderer is shared boot/UI support. RAM limits and request
addresses live in `src/loader_layout.h`; Python tools read that same header.

## License

MIT, see [LICENSE](LICENSE). The BIOS kernel restoration follows the approach of
[tonyhax](https://github.com/socram8888/tonyhax) (WTFPL); it calls the console's
own ROM routines and contains no BIOS code.
