# Changelog

All notable changes to **PS5_CoolBoarders2** (`PPSA99396`) are documented in this file.

## [0.1.0] - 2026-12-26

Initial playable PlayStation 5 static recompilation release of **Cool Boarders 2 (USA, SCUS-94358)** matching direct PS1 visuals and behavior.

### Added
- Native PS5 AMD Zen 2 (`-march=znver2`) port layer (`ps5/cmake/ps5-cb2.cmake`, `ps5/src/`, `ps5/sdl/`, `ps5/tools/`).
- Automated upstream patcher (`ps5/tools/apply-ps5-patches.py`) targeting `CorrieDivitt/Cool-Boarders-2-recomp` (`8bf4ac4`) and `mstan/psxrecomp` (`b263b85`).
- Native RADV Vulkan rendering (`PSX_HAVE_VULKAN=1`) with pinned `VULKAN_SDK` and all 9 embedded SPIR-V shaders.
- Open-source OpenBIOS LLE integration (`bios/openbios.bin`) requiring zero proprietary Sony BIOS files.
- Full CD-DA audio (21 tracks), SPU mixing, and FMV playback via `SDL_ps5audio`.
- Automatic DualSense controller binding for Player 1 and Player 2 via `libScePad` and `ps5/config/input.ini`.
- Static `.bss` memory optimization shrinking 27 desktop diagnostic ring buffer macros across 18 runtime files from `567.50 MiB` down to `106.30 MiB`, paired with `1 GiB` `flexibleMemorySize` in `param.json`.
- 28 POSIX and socket compatibility shims in `ps5/src/shims.c` and `ps5/tools/link-title.sh` to eliminate null runtime imports.
- PS5 sandbox environment initialization (`HOME`, `TMPDIR`, `XDG_*`, `PSX_NO_LAUNCHER=1`, `/app0` anchoring, writable `/app0/userdata/` tree) and async-signal-safe crash backtrace logging to `/app0/userdata/boot.log`.
- Clean-room Builder Kit packaging (`ps5/tools/package-builder-kit.sh`) with full license and attribution bundle (`LICENSING.md`, `licenses/`).

### Verified On Hardware
- Tested on PlayStation 5 (Firmware 13.42, Y2JB + ShadowMountPlus + PS5Upload): boots through logos, intro FMV, and menus, and completes a full race with working audio and DualSense controls.
