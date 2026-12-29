# Licensing and Third-Party Attributions

`PS5_CoolBoarders2` is a clean-room, non-commercial PlayStation 5 porting layer and Builder Kit for **Cool Boarders 2** (PlayStation, 1997, `SCUS-94358`).

## Zero Copyrighted Game Assets Policy

This repository and all Builder Kit releases contain **zero copyrighted game assets**:

- No PlayStation disc images (`.bin`, `.cue`, `.chd`, `.iso`)
- No extracted game executables (`SCUS_943.58`) or game data
- No statically recompiled game C sources (`generated/SCUS_943.58_*.c`)
- No compiled PS5 game executables (`eboot.bin`, `eboot.elf`)
- No proprietary Sony PlayStation BIOS (`SCPH1001.BIN`); builds use open-source **OpenBIOS**

You must supply your own legally dumped copy of **Cool Boarders 2 (USA)** (`SCUS-94358`). All translation, compilation, and signing happen locally on your machine. Do not redistribute the resulting `eboot.bin` or `PPSA99396` package.

## Component License Matrix

| Component | Source / Author | License | License File |
| :--- | :--- | :--- | :--- |
| **PS5_CoolBoarders2 Port Glue** (`ps5/cmake/`, `ps5/config/`, `ps5/src/startup.c`, `ps5/src/psx_fiber_ps5.c`, `ps5/src/gpu_gl_stub.c`, `ps5/tools/apply-ps5-patches.py`, `ps5/tools/build.sh`, `ps5/tools/link-title.sh`) | SaltEntrepreneur8534 | MIT | `LICENSE` |
| **Cool-Boarders-2-recomp** (commit `8bf4ac4`) | CorrieDivitt & contributors (`github.com/CorrieDivitt/Cool-Boarders-2-recomp`) | PolyForm Noncommercial 1.0.0 | `licenses/CoolBoarders2-Recomp-LICENSE.txt`, `licenses/CoolBoarders2-Recomp-LEGAL.md` |
| **psxrecomp** (commit `b263b85`) | mstan & contributors (`github.com/mstan/psxrecomp`) | PolyForm Noncommercial 1.0.0 | `licenses/psxrecomp-LICENSE.txt`, `licenses/psxrecomp-THIRD_PARTY_ATTRIBUTION.md` |
| **OpenBIOS** (`bios/openbios.bin`) | PCSX-Redux authors (`github.com/grumpycoders/pcsx-redux`) | MIT (+ uC-sdk permissive notices) | `licenses/OpenBIOS-LICENSE.txt` |
| **PS5_Vulkan & PS5_Mesa (RADV)** + `platform.c`/`platform.h`/`shims.c`/`png-to-title-dds.py` | Mihawk-99 (`github.com/mihawk-99/PS5_Vulkan`) & Mesa contributors | GPL-3.0-or-later / MIT / Mesa | `licenses/PS5_Vulkan-LICENSE.txt`, `licenses/GPL-3.0.txt`, `licenses/MIT.txt` |
| **PS5 Payload SDK** (`prospero-clang`, `prospero-lld`, PRX stubs) | John Törnblom (`github.com/ps5-payload-dev/sdk`) | GPL-3.0-or-later | `licenses/GPL-3.0.txt` |
| **SDL3 + PS5 Video/Audio/Joystick Drivers** (`ps5/sdl/SDL_ps5*.c`) | SDL contributors (`github.com/libsdl-org/SDL`) & Mihawk-99 | Zlib | `licenses/Zlib.txt` |
| **Runtime Third-Party Libraries** (`libchdr`, `libwebp`, `toml11`, `json11`, `stb_image`, `xxhash`, `zlib`, `fmt`) | Respective authors | Permissive (MIT / BSD / Zlib) | `licenses/psxrecomp-runtime/` |

## Non-Commercial Restriction

Because both `Cool-Boarders-2-recomp` and `psxrecomp` are licensed under the **PolyForm Noncommercial License 1.0.0**, any Builder Kit or compiled build produced with this project may only be used for non-commercial purposes.

## Trademarks

PlayStation, PS1, PS5, DualSense, and Cool Boarders 2 are trademarks or registered trademarks of Sony Interactive Entertainment Inc., UEP Systems, or their respective owners. This project is an independent, unofficial homebrew effort and is not affiliated with or endorsed by any rights holder.

### xBRZ 1.9
- **Author:** Zenju
- **License:** GNU General Public License v3.0 (GPL-3.0) - full text in [`licenses/xBRZ-License.txt`](licenses/xBRZ-License.txt)
- **Usage:** Cross-compiled via `ps5/tools/setup-xbrz.sh` into `.deps/xbrz-ps5/lib/libxbrz.a` and used by `ps5/src/ps5_xbrz_cache.c` for async 4x 2D/UI upscaling.
