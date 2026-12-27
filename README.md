# PS5_CoolBoarders2

Native PlayStation 5 static recompilation port of **Cool Boarders 2** (USA, `SCUS-94358`) built on `CorrieDivitt/Cool-Boarders-2-recomp`, `mstan/psxrecomp`, and `mihawk-99/PS5_Vulkan` (native RADV Vulkan).

Instead of running a software emulator, the original PS1 MIPS R3000A executable is statically recompiled ahead-of-time into C and cross-compiled directly into native PlayStation 5 AMD Zen 2 (`-march=znver2`) machine code.

> **Bring Your Own Disc:** This repository and all Builder Kit releases contain **zero** copyrighted game files, BIOS dumps, generated game C code, or prebuilt `eboot.bin` binaries. You supply your own legally dumped copy of **Cool Boarders 2 (USA)** (`SCUS-94358`) and build the PS5 package locally on your machine.

---

## v0.1.0 Release Summary (Initial Playable Direct PS1 Port)

Version `v0.1.0` establishes the verified, faithful PS1 baseline running natively on jailbroken PS5 hardware (tested on PS5 Firmware `13.42` via Y2JB, `kstuff`, and ShadowMountPlus):

- **Native Zen 2 Execution:** Statically recompiled `SCUS_943.58` running natively with open-source **OpenBIOS** (zero proprietary Sony BIOS required).
- **Native RADV Vulkan Rendering:** Hardware Vulkan presentation (`PSX_HAVE_VULKAN=1`) with all 9 embedded SPIR-V shaders and stock faithful PS1 presentation (`1x` internal scale, `4:3` aspect ratio).
- **Full Audio & FMV Playback:** 21-track CD-DA music, SPU sound effects, and intro FMVs via `SDL_ps5audio` (`libSceAudioOut`).
- **DualSense Controls:** Automatic Player 1 and Player 2 DualSense binding via `libScePad` and `input.ini`.
- **Playable End-to-End:** Boots cleanly through logos, FMV, and title menu into full playable races with memory card saving under `/app0/saves`.
- **PS5 Memory & Crash Hardening:** Static `.bss` reduced from `567.50 MiB` to `106.30 MiB`, 28 POSIX shims wired in `shims.c`, writable sandbox paths initialized under `/app0/userdata/`, and async-signal-safe crash backtrace logging to `/app0/userdata/boot.log`.

High-resolution 4K RADV enhancements (lifted internal scale, widescreen, PGXP, real-time GPU xBR texture filtering, and post-processing) are planned for `v0.2.0+`.

---

## Requirements

- A jailbroken PlayStation 5 capable of running unsigned homebrew apps (tested on FW `13.42` with ShadowMountPlus and PS5Upload).
- Your own legally dumped **Cool Boarders 2 (USA)** (`SCUS-94358`) multi-track BIN/CUE dump (21 tracks total):
  - `Cool Boarders 2 (USA).cue`
  - `Cool Boarders 2 (USA) (Track 01).bin` through `Track 21.bin`
  - Track 01 expected digests: `154,759,248` bytes | MD5 `641ea195e364eca98579f9a47cf0c796` | SHA-1 `a6e71a783e06e6862c2d406eb8dc885201aa6108` | CRC32 `467c37cd`
- **To use the Builder Kit:** Linux (`x86_64`) or Windows 10/11 with WSL2 (Ubuntu) + Python 3 (`python3`).

---

## Quick Start: Using the Builder Kit

1. Download `PS5_CoolBoarders2-BuilderKit-Linux-v0.1.0.zip` from the **Releases** page and extract it.
2. Copy your entire 21-track **Cool Boarders 2 (USA)** dump (`.cue` + all 21 `.bin` files) into the kit's `disc/` folder.
3. Run the builder:
   - **Windows (WSL2):** Double-click `build.cmd` (or run `build.cmd` from Command Prompt).
   - **Linux / WSL2 terminal:** Run `bash build.sh` inside the extracted Builder Kit directory.
4. When the build finishes, your ready-to-install PS5 app folder is generated at:

```text
dist/PPSA99396/
```

The Builder Kit verifies your disc, extracts `SCUS_943.58`, translates it into C locally via `psxrecomp-game`, compiles only those 18 generated C files with the bundled PS5 Zen 2 toolchain, links them against the clean prebuilt runtime + RADV + SDL3 libraries, signs `eboot.bin`, and stages your disc tracks, OpenBIOS, configs, and `sce_sys` metadata into `dist/PPSA99396/`.

---

## Installing on PS5

1. Upload the complete `dist/PPSA99396/` folder to your PS5 over LAN or Wi-Fi (for example, using **PS5Upload**) into:

```text
/data/homebrew/PPSA99396
```

2. Mount and launch **Cool Boarders 2** (`PPSA99396`) from the PS5 home screen using your homebrew mounter (such as ShadowMountPlus).
3. On future updates, overwrite updated files (such as `eboot.bin` or `game.toml`) without touching `/data/homebrew/PPSA99396/saves`.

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

Mappings can be customized in `PPSA99396/input.ini`.

---

## Building From Full Source (Developers)

If you want to rebuild the entire runtime, SDL3, and RADV stack from source on Linux/WSL2:

1. Clone and build [`mihawk-99/PS5_Vulkan`](https://github.com/mihawk-99/PS5_Vulkan) (providing `ps5-payload-sdk`, `radv-release`, `libc.prx`, and `ps5-native-tool`) alongside this repo at `../PS5_Vulkan`.
2. Clone [`CorrieDivitt/Cool-Boarders-2-recomp`](https://github.com/CorrieDivitt/Cool-Boarders-2-recomp) (commit `8bf4ac4`) with its `psxrecomp` submodule (`b263b85`) into `.deps/cb2-upstream`.
3. Place your 21-track *Cool Boarders 2 (USA)* dump into `.deps/cb2-upstream/disc/`, build the host `psxrecomp-game` tool, and generate `.deps/cb2-upstream/generated/SCUS_943.58_*.c`.
4. Run `bash ps5/tools/build.sh` to patch upstream sources (`apply-ps5-patches.py`), cross-compile, link, and sign `dist/PPSA99396/eboot.bin`.
5. Run `bash ps5/tools/package-builder-kit.sh 0.1.0` to package a clean-room Builder Kit ZIP.

See [`SAVE_STATE.md`](SAVE_STATE.md) for the complete technical architecture, every PS5 bring-up fix, and exact reproduction details.

---

## Troubleshooting

- **Startup or runtime diagnostics:** Check `/data/homebrew/PPSA99396/userdata/boot.log` on the PS5. If a signal crash ever occurs, `startup.c` writes the signal number, fault address, and frame-pointer backtrace directly to that log.
- **Disc verification failed:** Confirm you have the exact 21-track **Cool Boarders 2 (USA)** (`SCUS-94358`) Redump-format BIN/CUE set and that all filenames match the `.cue` sheet inside `disc/`.

---

## Credits & Legal

- **CorrieDivitt & contributors:** [`Cool-Boarders-2-recomp`](https://github.com/CorrieDivitt/Cool-Boarders-2-recomp)
- **mstan & contributors:** [`psxrecomp`](https://github.com/mstan/psxrecomp)
- **Mihawk-99:** [`PS5_Vulkan`](https://github.com/mihawk-99/PS5_Vulkan), PS5 RADV integration, and PS5 SDL3 platform drivers
- **John Törnblom:** [`ps5-payload-dev/sdk`](https://github.com/ps5-payload-dev/sdk)
- **PCSX-Redux authors:** OpenBIOS
- **SDL contributors:** SDL3

See [`LICENSING.md`](LICENSING.md) and the `licenses/` folder for complete license texts and non-commercial terms.
