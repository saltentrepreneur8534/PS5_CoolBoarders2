# PS5_CoolBoarders2 Master Technical Report & Save State (v0.3.0)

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

## 2. Engineering Log: Root Causes & Fixes (v0.1.0 -> v0.3.0)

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

### 2.10 v0.2.1 Vulkan Work Command-Buffer Leak Fix (`PS5_WORK_CB_REUSE_FIX`)
- **Symptom:** Progressive FPS drop (down to ~31-38 fps) accompanied by stuttering SFX, announcer, and CD-DA music after ~5-7 minutes of continuous play (notably across Competition Slope Qualifier and Race 2).
- **Root Cause:** `begin_oneshot()` in `gpu_vk_renderer.c` called `vkAllocateCommandBuffers()` on every `gpu_sync()` without ever calling `vkFreeCommandBuffers()`. Because `vkResetCommandPool()` resets every allocated handle rather than freeing it, `s_work_pool` accumulated tens of thousands of leaked `VkCommandBuffer` handles, making every `gpu_sync()` linearly slower on the CPU.
- **Fix:** Added section `#12` (`PS5_WORK_CB_REUSE_FIX`) to `ps5/tools/apply-ps5-patches.py` to reuse one persistent `s_work_cb_handle` and reset `s_work_pool` in O(1) time with flags `0`, plus a `s_work_cb_handle` release-gate check in `ps5/tools/package-builder-kit.sh`. Verified locked `60.0 fps` across a 21-minute Competition run with zero gameplay audio underruns.

---

### 2.11 v0.3.0 Motion Flicker Fix, Tighter 3D Seams & Zen 2 4x xBRZ 1.9 Cache
- **3D Flicker & Slope Shimmer:** Split 2D UI from 3D geometry explicitly via `a_raw` bits (`is_2d`, `is_xbrz`, `xbrz_stp`), removed the `0.5 -> 1.0` nearest-neighbor cliff in `geo_tex.frag`, replaced integer-snapping aniso with a fixed 4-tap continuous bilinear `aniso_bilerp`, and gated hardware conservative rasterization off by default (`PSX_VK_CONSERVATIVE_RAST=1` opt-in) to stop grazing sliver flashes on boarder and prop models.
- **Geometry Seams:** Ported area-gated, mitre-clamped `vk_seam_expand()` (`0.28` native px default, `PSX_VK_SEAM_PX` override, skipped on `< 24 px^2` character tris) to `gpu_vk_renderer.c` with barycentric UV/RGB/`q` extrapolation.
- **Zen 2 4x xBRZ 1.9 Cache:** Added `ps5/src/ps5_xbrz_cache.{h,c}` + `ps5/tools/setup-xbrz.sh` backed by a persistent `4096x4096` Vulkan atlas (`set = 0, binding = 1` `u_xbrz`) with 16x16 VRAM gen tracking, 1-px transparent-border RGB dilation, mixed-STP fallback, and a 4-mutation churn guard.
- **Present Pass Balance:** Weighted CAS delta by `(1.0 - edge_blend)` at `0.30` strength so FXAA owns detected edges, and tightened alpine snow bloom (`0.86` threshold, `0.14` gain).

## 3. Verified v0.3.0 Save State Block

```text
=== PS5_COOLBOARDERS2 MASTER SAVE STATE (v0.3.0) ===
DATE:           2026-12-28
TAG / BRANCH:   v0.3.0 / 100037c (main)
TITLE:          Cool Boarders 2 (USA) - SCUS-94358
PS5 TITLE ID:   PPSA99396
CONTENT ID:     UP9000-PPSA99396_00-COOLBOARDERS2PS5
UPSTREAM PINS:
- CorrieDivitt/Cool-Boarders-2-recomp : 8bf4ac4
- mstan/psxrecomp                     : b263b85
TARGET:         PlayStation 5 (Zen 2 -march=znver2, RADV Vulkan, FW 13.42 tested)
STATUS:         RELEASED - FLICKER FIX, TIGHTER SEAMS & ZEN 2 4X XBRZ 1.9 (v0.3.0)
- Verified on PS5 across a 21-minute multi-race Competition run:
  - Locked 60.0 fps, vk present 0.3-0.9 ms, guest 8.0-11.2 ms
  - Zero gameplay audio underruns, steady CD-DA (+375 sectors/5s)
  - [video] scale=6x ir=-106 aspect=16:9 texfilter=3 geom=1 persp=1
  - [vk] swapchain=3840x2160 scale=6x texfilter=3 conservative_rast=1
- FMV/2D auto-pillarboxed (force43=1, 480..3360); 3D gameplay edge-to-edge (0..3840)
- Zero vertical 12.5%/87.5% clipping bars across gameplay modes (CB2_WS_FRUSTUM_FIX)
- Zero s_work_pool command-buffer growth across extended sessions (PS5_WORK_CB_REUSE_FIX)
- apply-ps5-patches.py (12 sections): verified fresh & idempotent pass
VERIFIED ARTIFACTS:
- Builder Kit ZIP  : PS5_CoolBoarders2-BuilderKit-Linux-v0.3.0.zip (96,535,736 bytes, SHA-256 dc83838397f0b5bfba6aaa729917ee2289612aa96279ae186e51df1bd5ea4d90)
- Builder Kit SHA  : c8f092d3a94098d088285bc5a468fd57f24f9486bf6cb2e7d47092ad49735f8d
- Clean-Room Audit : 0 disc images, 0 generated C files, 0 compiled eboot binaries
- Local eboot.bin  : 38,278,346 bytes (NOT distributed)
- Local eboot SHA  : 19869cb8f66d8b615f655623c7d13c92544df9bff165696ab5aee7f069f6759d
- Static .bss      : 106.30 MiB (down from 567.50 MiB)
=== END SAVE STATE ===
```
