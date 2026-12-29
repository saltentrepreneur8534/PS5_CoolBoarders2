# PS5_CoolBoarders2 v0.3.0

Native PlayStation 5 static recompilation port of **Cool Boarders 2** (USA, `SCUS-94358`) featuring a **4K RADV visual overhaul** and **edge-to-edge 16:9 widescreen**, built on [`CorrieDivitt/Cool-Boarders-2-recomp`](https://github.com/CorrieDivitt/Cool-Boarders-2-recomp), [`mstan/psxrecomp`](https://github.com/mstan/psxrecomp), and [`mihawk-99/PS5_Vulkan`](https://github.com/mihawk-99/PS5_Vulkan) (native RADV Vulkan).

Instead of running a software emulator, the original PS1 MIPS R3000A executable is statically recompiled ahead-of-time into C and cross-compiled directly into native PlayStation 5 AMD Zen 2 (`-march=znver2`) machine code.

> **Bring Your Own Disc (Non-Commercial):** This repository and all Builder Kit releases contain **zero** copyrighted game files, BIOS dumps, generated game C code, or prebuilt `eboot.bin` binaries. You supply your own legally dumped copy of **Cool Boarders 2 (USA)** (`SCUS-94358`) and build the PS5 package locally on your machine.

---

## v0.3.0 Release Summary (Flicker Fix, Tighter Seams, Zen 2 4x xBRZ 1.9 & 4K 16:9)

Version `v0.3.0` builds on the locked 60.0 fps 4K/16:9 RADV baseline (tested on PS5 Firmware `13.42` via Y2JB, `kstuff`, ShadowMountPlus, and PS5Upload) with flicker-free 3D rendering, tighter geometry seams, and multi-threaded 4x xBRZ 1.9 2D/UI upscaling:

- **Edge-to-Edge 16:9 Widescreen (`CB2_WS_FRUSTUM_FIX`):** Fixes the vertical clipping bars at `12.5%` and `87.5%` screen width caused by hardcoded 4:3 frustum-plane math in `SCUS_943.58` (`func_80020E1C` -> `0x800502CC` / `0x800502D0`). Widens the 3D clipper dynamically across all nine 3D gameplay modes (`FREE`, `VS`, `HP`, `BP`, `TM`, `OMT`, `SBC1`, `SBC2`, `COMB`) and stays synced on live aspect changes, while keeping FMV and 2D screens properly pillarboxed at 4:3.
- **Sustained 60 FPS Stability Fix (`PS5_WORK_CB_REUSE_FIX`):** Eliminated a Vulkan `s_work_pool` command-buffer handle leak in `gpu_vk_renderer.c` that caused progressive frame-time slowdown and CD-DA/audio stuttering during extended sessions (such as multi-race Competition mode). Verified locked `60.0 fps` across 21+ minutes of continuous play with zero gameplay audio underruns.
- **Zen 2 4x xBRZ 1.9 2D/UI Upscaling (`ps5_xbrz_cache.c`):** Async 4-thread Zen 2 xBRZ 1.9 (ABGR8888) texture cache backed by a persistent `4096x4096` Vulkan atlas (`set = 0, binding = 1`) for crisp 2D menus, fonts, rider portraits, and HUD icons with 1-px transparent-border RGB dilation (zero dark alpha haloing) and a churn guard for animated VRAM regions.
- **Flicker-Free 3D Slopes & Tighter Seams (`v0.3.0-flicker-seam-xbrz.patch`):** Explicit 2D/3D filtering split (`a_raw` flags), fixed 4-tap continuous bilinear-tapped anisotropic filtering (`aniso_bilerp`, removing the `0.5 -> 1.0` nearest-neighbor cliff), area-gated mitre-clamped `vk_seam_expand()` (`0.28` native px) for subdivided snow/half-pipe T-junctions, and hardware conservative rasterization gated off by default to stop grazing sliver flashes on boarder and prop models.
- **Native 4K RADV Vulkan Pipeline:** Presents at `3840x2160` with `6x` internal resolution scaling by default (`6x`/`8x` override support), rebalanced 4K FXAA + off-edge FidelityFX CAS sharpening + tight alpine highlight bloom (`present.frag`), and FMV chroma smoothing.
- **Safe PGXP Enhancements:** Geometry correction, perspective-correct texturing, and PGXP CPU mode enabled by default, with PGXP depth buffer kept off to avoid near-plane snow and half-pipe dropouts.
- **Fast Loading & Native Zen 2 Execution:** `8x` virtual disc speed, fast boot, open-source **OpenBIOS** (zero proprietary Sony BIOS required), 21-track CD-DA music + SPU audio via `SDL_ps5audio`, and automatic Player 1 / Player 2 DualSense binding via `libScePad`.
- **Self-Contained Patches & Clean-Room Builder Kit Parity:** All v0.2.0 and v0.3.0 shader, renderer, runtime, seam/flicker, xBRZ, and frustum patches are tracked in `ps5/patches/` and `ps5/tools/apply-ps5-patches.py` (13 idempotent sections), with post-codegen frustum patching (`[2.5/4]`), bundled `libxbrz.a` + `xBRZ-License.txt`, and `v0.3.0` release-gate checks built into `ps5/tools/package-builder-kit.sh`.
- **PS5 Memory & Crash Hardening:** Static `.bss` trimmed from `567.50 MiB` to `106.30 MiB`, 28 POSIX shims wired in `shims.c`, writable sandbox paths under `/app0/userdata/`, and async-signal-safe crash backtrace logging to `/app0/userdata/boot.log`.

---

## Requirements

- A jailbroken PlayStation 5 capable of running unsigned homebrew apps (tested on FW `13.42` with Y2JB, `kstuff`, ShadowMountPlus, and PS5Upload).
- Your own legally dumped **Cool Boarders 2 (USA)** (`SCUS-94358`) multi-track BIN/CUE dump (21 tracks total):
  - `Cool Boarders 2 (USA).cue`
  - `Cool Boarders 2 (USA) (Track 01).bin` through `Track 21.bin`
  - Track 01 expected digests: `154,759,248` bytes | MD5 `641ea195e364eca98579f9a47cf0c796` | SHA-1 `a6e71a783e06e6862c2d406eb8dc885201aa6108` | CRC32 `467c37cd`
- **To use the Builder Kit:** Linux (`x86_64`) or Windows 10/11 with WSL2 (Ubuntu) + `clang`, `lld`, `llvm`, and `python3`:

```bash
sudo apt update && sudo apt install -y clang lld llvm python3
```

---

## Quick Start: Using the Builder Kit (v0.3.0)

1. Download **`PS5_CoolBoarders2-BuilderKit-Linux-v0.2.1.zip`** from the [**Releases**](https://github.com/saltentrepreneur8534/PS5_CoolBoarders2/releases/tag/v0.2.0) page and extract it.
   - **SHA-256:** `c8f092d3a94098d088285bc5a468fd57f24f9486bf6cb2e7d47092ad49735f8d` (`96,091,812` bytes)
2. Copy your entire 21-track **Cool Boarders 2 (USA)** dump (`.cue` + all 21 `.bin` files) into the kit's `disc/` folder.
3. Run the builder:
   - **Windows (WSL2):** Double-click `build.cmd` (or run `build.cmd` from Command Prompt).
   - **Linux / WSL2 terminal:** Run `bash build.sh` inside the extracted Builder Kit directory.
4. When the build finishes, your ready-to-install PS5 app folder is generated at:

```text
dist/PPSA99396/
```

The Builder Kit verifies your disc, extracts `SCUS_943.58`, translates it into C locally via `psxrecomp-game`, applies the `func_80020E1C` widescreen frustum fix (`[2.5/4]`), compiles those 18 generated C files with the bundled PS5 Zen 2 toolchain, links them against the clean prebuilt 4K RADV runtime, SDL3, and Zen 2 `libxbrz.a` libraries, signs `eboot.bin`, and stages your disc tracks, OpenBIOS, `v0.3.0` configs (`game.toml`, `input.ini`), and `sce_sys` metadata into `dist/PPSA99396/`.

---

## Installing on PS5

1. Upload the complete `dist/PPSA99396/` folder to your PS5 over LAN or Wi-Fi (for example, using **PS5Upload**) into:

```text
/data/homebrew/PPSA99396
```

2. Mount and launch **Cool Boarders 2** (`PPSA99396`) from the PS5 home screen using your homebrew mounter (such as ShadowMountPlus).
3. When upgrading from `v0.1.0`, `v0.2.0`, or `v0.2.1` to `v0.3.0`, overwrite both `eboot.bin` and `game.toml` inside `/data/homebrew/PPSA99396/` (keeping `/data/homebrew/PPSA99396/saves` intact).

---

## Controls (Default DualSense Mapping)

| PS1 Button | DualSense Input |
| :--- | :--- |
| D-Pad | D-Pad |
| Cross / Circle / Square / Triangle | Cross / Circle / Square / Triangle |
| L1 / R1 / L2 / R2 | L1 / R1 / L2 / R2 |
| L3 / R3 | L3 / R3 |
| Start / Select | Options / Touchpad |
| Left / Right Stick | Left / Right Stick |

Save states are accessible in-game with **Touchpad + L3**. Mappings can be customized in `PPSA99396/input.ini`.

---

## Building From Full Source (Developers)

If you want to rebuild the entire runtime, shaders, SDL3, and RADV stack from source on Linux/WSL2:

1. Clone and build [`mihawk-99/PS5_Vulkan`](https://github.com/mihawk-99/PS5_Vulkan) (providing `ps5-payload-sdk`, `radv-release`, `libc.prx`, and `ps5-native-tool`) alongside this repo at `../PS5_Vulkan`.
2. Clone [`CorrieDivitt/Cool-Boarders-2-recomp`](https://github.com/CorrieDivitt/Cool-Boarders-2-recomp) (commit `8bf4ac4`) with its `psxrecomp` submodule (`b263b85`) into `.deps/cb2-upstream`.
3. Place your 21-track *Cool Boarders 2 (USA)* dump into `.deps/cb2-upstream/disc/`, build the host `psxrecomp-game` tool, and generate `.deps/cb2-upstream/generated/SCUS_943.58_*.c`.
4. Run `bash ps5/tools/build.sh` to build `libxbrz.a` (`setup-xbrz.sh`), apply all 13 PS5/v0.2.0/v0.3.0 patches (`apply-ps5-patches.py`), cross-compile, link, and sign `dist/PPSA99396/eboot.bin`.
5. Run `bash ps5/tools/package-builder-kit.sh 0.3.0` to verify the v0.3.0 release gate and package a clean-room Builder Kit ZIP.

See [`SAVE_STATE.md`](SAVE_STATE.md) for the complete technical architecture, every PS5 bring-up and v0.2.0/v0.3.0 engineering fix, and exact reproduction metrics.

---

## Troubleshooting

- **Startup or runtime diagnostics:** Check `/data/homebrew/PPSA99396/userdata/boot.log` on the PS5. A healthy v0.3.0 boot logs `[video] scale=6x ir=-106 aspect=16:9 texfilter=3 geom=1 persp=1`, `[vk] swapchain=3840x2160 scale=6x texfilter=3`, and `[xbrz] cache init: atlas=4096x4096 workers=4 (Zen2 xBRZ 1.9)`. If a signal crash ever occurs, `startup.c` writes the signal number, fault address, and frame-pointer backtrace directly to that log.
- **Game still renders in 4:3 after upgrading from v0.1.0:** Make sure you updated `/data/homebrew/PPSA99396/game.toml` alongside `eboot.bin`.
- **Disc verification failed:** Confirm you have the exact 21-track **Cool Boarders 2 (USA)** (`SCUS-94358`) Redump-format BIN/CUE set and that all filenames match the `.cue` sheet inside `disc/`.

---

## Credits & Acknowledgments

This PS5 port stands on the work of the following upstream projects and developers:

- **CorrieDivitt & contributors:** [`Cool-Boarders-2-recomp`](https://github.com/CorrieDivitt/Cool-Boarders-2-recomp) (commit `8bf4ac4`) — *Cool Boarders 2* static recompilation config, Ghidra function seeds, and title mods
- **mstan & contributors:** [`psxrecomp`](https://github.com/mstan/psxrecomp) (commit `b263b85`) — PS1 MIPS-to-C static recompiler, runtime, and Vulkan renderer
- **Mihawk-99 & Mesa contributors:** [`PS5_Vulkan`](https://github.com/mihawk-99/PS5_Vulkan) & PS5_Mesa (RADV) — native PS5 RDNA 2 Vulkan driver, platform glue, and PS5 SDL3 video/audio/joystick drivers
- **John Törnblom & contributors:** [`ps5-payload-dev/sdk`](https://github.com/ps5-payload-dev/sdk) — PS5 cross-compilation toolchain (`prospero-clang`, `prospero-lld`) and PRX stubs
- **PCSX-Redux authors:** [`OpenBIOS`](https://github.com/grumpycoders/pcsx-redux) — clean-room open-source PS1 BIOS
- **SDL contributors:** [`SDL3`](https://github.com/libsdl-org/SDL) — cross-platform media abstraction layer
- **PS5 Homebrew Community:** Y2JB, `kstuff`, ShadowMountPlus, and PS5Upload developers for making native homebrew testing on PS5 possible

---

## Legal Notice & Licensing

- **No Copyrighted Assets:** This repository and all Builder Kit archives contain zero copyrighted PlayStation disc images, extracted game binaries (`SCUS_943.58`), generated game C sources, compiled PS5 `eboot.bin` executables, or proprietary Sony BIOS dumps. You must provide your own legally dumped copy of **Cool Boarders 2 (USA)** (`SCUS-94358`), and you must not redistribute your locally compiled `eboot.bin` or `PPSA99396` package.
- **Non-Commercial Use Only:** Because upstream `Cool-Boarders-2-recomp` and `psxrecomp` are licensed under the **PolyForm Noncommercial License 1.0.0**, this project, its Builder Kits, and any compiled builds produced with it are strictly for **non-commercial** personal use. The original PS5 port glue in this repository is licensed under the MIT License (`LICENSE`).
- **Trademarks:** PlayStation, PS1, PS5, DualSense, and *Cool Boarders 2* are trademarks or registered trademarks of Sony Interactive Entertainment Inc., UEP Systems, or their respective owners. This project is an independent, unofficial homebrew effort and is not affiliated with, sponsored by, or endorsed by any rights holder.

See [`LICENSING.md`](LICENSING.md) and the [`licenses/`](licenses/) directory for complete component license texts and third-party notices.
