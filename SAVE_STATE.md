# PS5_CoolBoarders2 Master Technical Report & Save State (v0.1.0)

This document records the exact engineering decisions, root causes, patches, upstream commits, and build parameters required to reproduce the playable **v0.1.0** PS5 port of **Cool Boarders 2 (USA, SCUS-94358)** from scratch.

---

## 1. Architecture & Pinned Upstream Stack

| Component | Repository / Source | Pinned Commit / Version | Purpose |
| :--- | :--- | :--- | :--- |
| Game Recomp & Mods | `https://github.com/CorrieDivitt/Cool-Boarders-2-recomp` | `8bf4ac4` | Memory map, `seeds/ghidra_funcs.txt`, `game.toml`, disc verification, and game-owned mods |
| Recompiler & PS1 Runtime | `https://github.com/mstan/psxrecomp` | `b263b85` | MIPS-to-C static recompiler (`psxrecomp-game`), GPU/GTE/SPU/CD-ROM/SIO runtime, Vulkan renderer, and framework mods |
| PS1 BIOS | OpenBIOS (bundled in `psxrecomp/bios/openbios.bin`) | Upstream pinned | Clean-room LLE PS1 BIOS (zero proprietary Sony BIOS required) |
| PS5 Vulkan Driver | `https://github.com/mihawk-99/PS5_Vulkan` + PS5_Mesa (RADV) | Local native build | Vulkan 1.4+ driver on PS5 RDNA 2 (`libSceAgc` / `libSceVideoOut`), `libc.prx`, `ps5-native-tool` |
| PS5 Toolchain | `https://github.com/ps5-payload-dev/sdk` | Bundled via `PS5_Vulkan` | `prospero-clang`, `prospero-lld`, PS5 PRX stubs, `prospero.cmake` |
| Platform / Media | SDL3 + `ps5/sdl/SDL_ps5{video,audio,joystick}.c` | Patched via `setup-sdl.sh` | Native PS5 VideoOut, `libSceAudioOut`, and `libScePad` DualSense input |

---

## 2. Engineering Log: Root Causes & Fixes That Made v0.1.0 Work

Every failure encountered during PS5 bring-up fell into six layers:

### 2.1 Static `.bss` Memory Footprint (567.50 MiB -> 106.30 MiB)
- **Symptom:** Immediate PS5 kernel panic on launch before user code ran.
- **Root Cause:** Desktop diagnostic ring buffers in `psxrecomp` (27 macros across 18 runtime headers/sources such as `FNTRACE_RING_CAP`, `SIO_TRACE_CAP`, `SIO_IRQ_RING_CAP`, `DEVTRACE_RING_CAP`, `SPU_EVENT_CAP`, `REC_CAP`) inflated static `.bss` to `567.50 MiB`, exceeding the PS5 title static segment limit.
- **Fix:** Wrapped all 27 desktop ring-buffer capacity macros with `#if defined(PS5)` shrinking each to `256` / `256u` (preserving multi-line C block comments in `device_trace.c` and `parity_trace.c`), cutting `.bss` by 81% to `106.30 MiB`. Set `kernel.flexibleMemorySize` to `1073741824` (1 GiB) in `ps5/sce_sys/param.json`.

### 2.2 Vulkan RADV Backend Wiring (`PSX_HAVE_VULKAN=1`)
- **Symptom:** Build silently fell back to an inert OpenGL stub (`gpu_gl_stub.c`), producing a black screen.
- **Root Cause:** Automatic Ninja CMake reconfigures ran without `VULKAN_SDK` in the environment, causing `runtime.cmake` to drop `-DPSX_HAVE_VULKAN=1` and compile `gpu_vk_renderer.c` as a no-op stub.
- **Fix:** Pinned `set(ENV{VULKAN_SDK} "${PS5_VULKAN_DIR}/.deps/native/radv-release")` and `Vulkan_INCLUDE_DIR` directly inside `ps5/cmake/ps5-cb2.cmake`. Verified `vk_renderer_init_context`, `create_swapchain`, `VK_BACKEND`, and all 9 embedded SPIR-V shaders link cleanly into `eboot.bin`.

### 2.3 POSIX Null Imports & `/app0` Path Anchoring (`SIGSEGV`)
- **Symptom:** Immediate crash inside `std::filesystem::__current_path()` during `PSXRecompV4::regional::load("")`.
- **Root Cause:** On PS5, `argv[0]` is empty and `getcwd`/`chdir` resolved as un-shimmed undefined symbols (`U` -> null import). Calling `fs::absolute("")` jumped to `0x0`.
- **Fix:**
  - Added `ps5dl_getcwd` (returning `"/app0"`) and `ps5dl_chdir` to `ps5/src/shims.c` and wired `--defsym` remapping in `ps5/tools/link-title.sh`.
  - Patched `exe_dir_from_argv()` in `psxrecomp/runtime/src/main.cpp` to return `fs::path("/app0")` on PS5.
  - Short-circuited `PSXRecompV4::regional::startup()` to `return -1;` in `psxrecomp/runtime/include/regional_launch.h`.

### 2.4 Sandbox Environment & Remaining POSIX/Socket Shims (`SIGABRT`)
- **Symptom:** Uncaught `std::filesystem` exception in `mod_runtime.cpp:188` (`media_cache_root()`) calling `temp_directory_path()`.
- **Root Cause:** `/tmp`, `HOME`, and `XDG_*` do not exist in a PS5 title sandbox, and 7 POSIX/socket symbols (`execv`, `getrusage`, `setitimer`, `accept`, `bind`, `listen`, `setsockopt`) were still un-shimmed.
- **Fix:**
  - In `ps5/src/startup.c`, created `/app0/userdata/{tmp,cache,config,data,screenshots}` and exported `HOME`, `TMPDIR`, `XDG_CACHE_HOME`, `XDG_CONFIG_HOME`, `XDG_DATA_HOME`, and `PSX_NO_LAUNCHER=1`.
  - Added all 7 missing shims to `ps5/src/shims.c` and `ps5/tools/link-title.sh` (28 shimmed symbols total), verified by `link-title.sh`'s zero-null-import gate.

### 2.5 Async-Signal-Safe Diagnostics & Crash Logger
- **Symptom:** `boot.log` remained empty on early crashes because `dup2()` conflicted with `libSceLibcInternal`.
- **Root Cause:** Redirecting file descriptors clashed with PS5 libc stream buffering and klog capture.
- **Fix:** Replaced `dup2()` in `ps5/src/startup.c` with direct unbuffered `open()`/`write()`/`close()` helpers (`ps5_diag_note`) and a signal handler (`SIGSEGV`, `SIGBUS`, `SIGILL`, `SIGABRT`, `SIGFPE`) logging fault address and frame-pointer backtrace to `/app0/userdata/boot.log`, hooked right after `psx_crash_trace_install_handlers()` in `main.cpp`.

### 2.6 DualSense Controller Activation
- **Symptom:** Game booted through logos, intro FMV, and title screen with working audio, but ignored all DualSense presses.
- **Root Cause:** `SDL_JOYSTICK_PS5=1` and `libScePad` were linked and active, but `open_player()` in `main.cpp` skips opening any SDL gamepad unless `g_players[s].kind == 2`. Desktop defaults Player 1 to keyboard (`kind == 1`) when no `settings.toml` exists.
- **Fix:** Forced `g_players[0..1].kind = 2` with empty GUID auto-select under `#if defined(PS5)` right before `refresh_player_devices()` in `main.cpp`, paired with `ps5/config/input.ini`.

---

## 3. Verified v0.1.0 Save State Block

```text
=== PS5_COOLBOARDERS2 MASTER SAVE STATE (v0.1.0) ===
DATE:           2026-12-26
TITLE:          Cool Boarders 2 (USA) - SCUS-94358
PS5 TITLE ID:   PPSA99396
CONTENT ID:     UP9000-PPSA99396_00-COOLBOARDERS2PS5
UPSTREAM PINS:
  - CorrieDivitt/Cool-Boarders-2-recomp : 8bf4ac4
  - mstan/psxrecomp                     : b263b85
TARGET:         PlayStation 5 (Zen 2 -march=znver2, RADV Vulkan, FW 13.42 tested)
STATUS:         PLAYABLE DIRECT PS1 PORT (v0.1.0 baseline)
  - Verified full race completion on PS5 console
  - Audio (21 CD-DA tracks + SPU) working
  - FMVs working
  - DualSense controls working (Player 1 & 2 auto-bound)
  - Stock faithful PS1 visuals (1x internal scale, 4:3, Vulkan present)
LOCAL VERIFIED BUILD METRICS (NOT DISTRIBUTED):
  - eboot.bin size : 38,206,282 bytes
  - eboot.bin sha256 : df03341e31df39b86f18363487de867acd65f8e9df799126d1b95eec5eac500e
  - Static .bss    : 106.30 MiB (down from 567.50 MiB)
  - Runtime .o     : 183 objects (0 dependencies on generated/)
  - Generated .o   : 18 objects (SCUS_943.58_full_00..16.c + SCUS_943.58_dispatch.c)
PORT FILES (ALL COMMITTED):
  - ps5/cmake/ps5-cb2.cmake
  - ps5/config/{game.toml,input.ini}
  - ps5/patches/sdl.patch
  - ps5/sce_sys/{icon0.png,param.json}
  - ps5/sdl/SDL_ps5{audio,joystick,video}.c
  - ps5/src/{gpu_gl_stub.c,platform.c,platform.h,psx_fiber_ps5.c,shims.c,startup.c}
  - ps5/stubs/libSceMouse_stub.c
  - ps5/tools/{apply-ps5-patches.py,build.sh,cc-init-array.sh,link-title.sh,package-builder-kit.sh,png-to-title-dds.py,setup-sdl.sh}
WIP NEXT MILESTONE (SAVED LOCALLY OUTSIDE GIT IN .wip-v0.2.0-4k/):
  - v0.2.0 PS5 4K RADV Visual Overhaul (6x/8x Vulkan scale, 16:9 native-wide,
    safe PGXP, GPU xBR + anisotropic filtering in geo_tex.frag, RDNA 2 conservative
    rasterization seam fix, 4K FXAA + FidelityFX CAS + bloom in present.frag,
    Touchpad+L3 in-game menu unlock, 8x CD speed).
=== END SAVE STATE ===
```
