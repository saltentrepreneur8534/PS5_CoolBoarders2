# PS5_CoolBoarders2 Master Technical Report & Save State (v0.2.0)

This document records the exact engineering decisions, root causes, patches, upstream commits, and build parameters required to reproduce the **v0.2.0** 4K RADV + edge-to-edge 16:9 widescreen PS5 port of **Cool Boarders 2 (USA, SCUS-94358)** from scratch.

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

## 2. Engineering Log: Root Causes & Fixes (v0.1.0 -> v0.2.0)

### 2.1 Static `.bss` Memory Footprint (567.50 MiB -> 106.30 MiB)
- **Symptom:** Immediate PS5 kernel panic on launch before user code ran.
- **Root Cause:** Desktop diagnostic ring buffers in `psxrecomp` (27 macros across 18 runtime headers/sources) inflated static `.bss` to `567.50 MiB`, exceeding the PS5 title static segment limit.
- **Fix:** Wrapped all 27 desktop ring-buffer capacity macros with `#if defined(PS5)` shrinking each to `256` / `256u`, cutting `.bss` by 81% to `106.30 MiB`. Set `kernel.flexibleMemorySize` to `1073741824` (1 GiB) in `ps5/sce_sys/param.json`.

### 2.2 Vulkan RADV Backend Wiring (`PSX_HAVE_VULKAN=1`)
- **Symptom:** Build silently fell back to an inert OpenGL stub (`gpu_gl_stub.c`), producing a black screen.
- **Root Cause:** Automatic Ninja CMake reconfigures ran without `VULKAN_SDK` in the environment, causing `runtime.cmake` to drop `-DPSX_HAVE_VULKAN=1`.
- **Fix:** Pinned `set(ENV{VULKAN_SDK} "${PS5_VULKAN_DIR}/.deps/native/radv-release")` and `Vulkan_INCLUDE_DIR` directly inside `ps5/cmake/ps5-cb2.cmake`. Verified all 9 embedded SPIR-V shaders compile via `embed_spirv.py` + `glslc` and link cleanly into `eboot.bin`.

### 2.3 POSIX Null Imports & `/app0` Path Anchoring (`SIGSEGV`)
- **Symptom:** Immediate crash inside `std::filesystem::__current_path()` during `PSXRecompV4::regional::load("")`.
- **Root Cause:** On PS5, `argv[0]` is empty and `getcwd`/`chdir` resolved as un-shimmed undefined symbols.
- **Fix:** Added `ps5dl_getcwd` (`"/app0"`) and `ps5dl_chdir` in `ps5/src/shims.c`, anchored `exe_dir_from_argv()` to `/app0` in `main.cpp`, and short-circuited `PSXRecompV4::regional::startup()` to `return -1;`.

### 2.4 Sandbox Environment & Remaining POSIX/Socket Shims (`SIGABRT`)
- **Symptom:** Uncaught `std::filesystem` exception in `mod_runtime.cpp:188` calling `temp_directory_path()`.
- **Root Cause:** `/tmp`, `HOME`, and `XDG_*` do not exist in a PS5 title sandbox, and 7 POSIX/socket symbols (`execv`, `getrusage`, `setitimer`, `accept`, `bind`, `listen`, `setsockopt`) were un-shimmed.
- **Fix:** Created `/app0/userdata/{tmp,cache,config,data,screenshots}` and exported sandbox env vars in `ps5/src/startup.c`; added all 28 POSIX shims in `ps5/src/shims.c` and `ps5/tools/link-title.sh`.

### 2.5 Async-Signal-Safe Diagnostics & Crash Logger
- **Fix:** Replaced `dup2()` in `ps5/src/startup.c` with direct unbuffered `open()`/`write()`/`close()` helpers (`ps5_diag_note`) and a signal handler (`SIGSEGV`, `SIGBUS`, `SIGILL`, `SIGABRT`, `SIGFPE`) writing fault address and frame-pointer backtrace to `/app0/userdata/boot.log`.

### 2.6 DualSense Controller Activation
- **Fix:** Forced `g_players[0..1].kind = 2` with empty GUID auto-select under `#if defined(PS5)` before `refresh_player_devices()` in `main.cpp`, paired with `ps5/config/input.ini`.

### 2.7 v0.2.0 4K RADV Visual Overhaul, 6x/8x Scaling & Safe PGXP
- **Changes:** Added GPU xBR + anisotropic filtering in `geo_tex.frag`, 4K FXAA + FidelityFX CAS + bloom in `present.frag`, RDNA 2 conservative rasterization and 4K swapchain enhancements in `gpu_vk_renderer.c`, and PS5 `!ws_offered` bypass + `PS5_DEFAULT_6X_SCALE` (`6x`/`8x`) + `ws_gte_game_mode_cfg = 1` defaults across `main.cpp` and `gpu.c`.
- **Packaging:** Extracted the full 5-file upstream delta into `ps5/patches/v0.2.0-4k-radv-overhaul.patch` (applied idempotently by `apply-ps5-patches.py` section `#11` with verified 0-diff parity on a fresh upstream archive) and updated `ps5/config/game.toml` to the 4K showcase preset (`6x`, `16:9`, `xbr`, PGXP geometry/perspective on, depth buffer off, `8x` disc speed, fast boot).

### 2.8 v0.2.0 Edge-to-Edge 16:9 Frustum Clipper Fix (`CB2_WS_FRUSTUM_FIX`)
- **Symptom:** In 16:9 widescreen, 3D geometry clipped cleanly along vertical lines at `12.5%` and `87.5%` of screen width.
- **Root Cause:** `SCUS_943.58` initializes the game's 3D frustum clipper width in `func_80020E1C` for a hardcoded 4:3 width (`320`), writing `slope_x` and `inv_slope_x` to `gp+88` / `gp+92` (`0x800502CC` / `0x800502D0`) used across all nine 3D overlays.
- **Fix:** Added `cb2_ws_frustum_widen_a1()` and `cb2_ws_frustum_apply_ram()` to `gpu.c` (hooked in `gpu_ws_configure()` for live aspect toggles) and injected the `func_80020E1C` call into `SCUS_943.58_full_04.c` via `apply-ps5-patches.py` section `#10` and `package-builder-kit.sh` post-codegen step `[2.5/4]`.

### 2.9 Clean-Room Builder Kit Release Gate (`RELEASE_GATE_V020`)
- **Fix:** Added pipe-free `grep -aFq` verification checks to `ps5/tools/package-builder-kit.sh` that abort packaging if staged `game.toml` lacks `aspect_ratio = "16:9"` / `internal_resolution = "6x"` or if staged `gpu.c.o`, `main.cpp.o`, or `gpu_vk_renderer.c.o` are missing the v0.2.0 hooks.

---

## 3. Verified v0.2.0 Save State Block

```text
=== PS5_COOLBOARDERS2 MASTER SAVE STATE (v0.2.0) ===
DATE:           2026-12-27
TAG / COMMIT:   v0.2.0 (21d26e46532ed402a3dfa80fa0056f5df8b50a11)
TITLE:          Cool Boarders 2 (USA) - SCUS-94358
PS5 TITLE ID:   PPSA99396
CONTENT ID:     UP9000-PPSA99396_00-COOLBOARDERS2PS5
UPSTREAM PINS:
- CorrieDivitt/Cool-Boarders-2-recomp : 8bf4ac4
- mstan/psxrecomp                     : b263b85
TARGET:         PlayStation 5 (Zen 2 -march=znver2, RADV Vulkan, FW 13.42 tested)
STATUS:         RELEASED - 4K RADV OVERHAUL & EDGE-TO-EDGE 16:9 WIDESCREEN (v0.2.0)
- Verified on PS5 from clean-room Builder Kit build:
  [video] scale=6x ir=-106 aspect=16:9 texfilter=3 geom=1 persp=1
  [vk] swapchain=3840x2160 scale=6x texfilter=3 conservative_rast=1
- FMV/2D auto-pillarboxed (force43=1, 480..3360); 3D gameplay edge-to-edge (0..3840)
- Zero vertical 12.5%/87.5% clipping bars across gameplay modes (CB2_WS_FRUSTUM_FIX)
- Fresh-clone apply-ps5-patches.py verification: 0 differences across CMakeLists.txt & psxrecomp/runtime/
VERIFIED ARTIFACTS:
- Builder Kit ZIP  : PS5_CoolBoarders2-BuilderKit-Linux-v0.2.0.zip (96,091,466 bytes)
- Builder Kit SHA  : fa25bf306a495089c4784ffbdea98ca2c56ccdaf501a419138f000add6efc0fe
- Clean-Room Audit : 0 disc images, 0 generated C files, 0 compiled eboot binaries
- Local eboot.bin  : 38,277,962 bytes (NOT distributed)
- Local eboot SHA  : 627890f2505cd75180239c793e7badbfbc7fca85c10b286daa14dc8ca3f4f8dd
- Static .bss      : 106.30 MiB (down from 567.50 MiB)
=== END SAVE STATE ===
```
