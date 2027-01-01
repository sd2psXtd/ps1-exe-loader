# Changelog

## 1.1.0 (2027-01-01)

- Started from a boot card, the loader finds the fastest rate that this console and
  its controllers allow, and goes slower if a read fails. Until now it read
  `BOOT.EXE` at the standard rate: 404 KB took 24 seconds, now it is four (measured
  on one PAL console; a bus with more noise gets a slower rate).
- MMCE FS has no checksum for file data, so every block is read twice and compared.
  An EXE can carry a checksum of its own in the header (`tools/exe_checksum.py`);
  then once is enough, and a file that was copied badly gets a message.
- `psx_exe_load()` has a new argument `check`; NULL is the old behaviour.

## 1.0.0 (2026-12-10)

First release, built on ps1-mmce 1.0.0.

- Standalone high-memory PS-X EXE loader (`mmce-loader.exe`) that boots
  `BOOT.EXE` from an MMCE device, plus the embeddable launch API
  (`psx_launch()`, `psx_embed_loader()`) for applications.
- PS-X header and range validation, BIOS kernel restoration before the
  handoff, dual-entry assembly, and the memory-layout contract in
  `src/loader_layout.h` (read by the Python tools).
- Images up to `0x801fe000` (YAREXE builds of Net Yaroze
  programs): the part above the loader is staged in VRAM and copied in
  after the BIOS restore.
- Reads at the payload speed of the caller's `mcfs` context, carried in the
  launch request, with the SDK's automatic fallback; the standard speed
  when started without a launcher.
- Error codes `PSX_EXE_INVALID` (-32) and `PSX_EXE_ADDRESS` (-33), outside
  the mcfs range.
- CMake and the Makefile check for ps1-mmce 1.x; Docker build and GitHub
  Actions CI.
