# Changelog

## 1.0.0 (2026-12-10)

First release, built on ps1-mmce 1.0.0.

- Standalone high-memory PS-X EXE loader (`mmce-loader.exe`) that boots
  `BOOT.EXE` from an MMCE device, plus the embeddable launch API
  (`psx_launch()`, `psx_embed_loader()`) for applications.
- PS-X header and range validation, BIOS kernel restoration before the
  handoff, dual-entry assembly, and the memory-layout contract in
  `src/loader_layout.h` (read by the Python tools).
- Images up to `0x801fe000` (YAREXE `.exee` builds of Net Yaroze
  programs): the part above the loader is staged in VRAM and copied in
  after the BIOS restore.
- Reads at the payload speed of the caller's `mcfs` context, carried in the
  launch request, with the SDK's automatic fallback; the standard speed
  when started without a launcher.
- Error codes `PSX_EXE_INVALID` (-32) and `PSX_EXE_ADDRESS` (-33), outside
  the mcfs range.
- CMake and the Makefile check for ps1-mmce 1.x; Docker build and GitHub
  Actions CI.
