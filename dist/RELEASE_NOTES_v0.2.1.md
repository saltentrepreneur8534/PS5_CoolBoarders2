Native PlayStation 5 static recompilation release (**v0.2.1**) of **Cool Boarders 2** (USA, `SCUS-94358`), fixing an extended-session Vulkan performance and audio regression on top of the `v0.2.0` 4K RADV widescreen showcase.

> **Bring Your Own Disc (Non-Commercial):** This Builder Kit contains **zero** copyrighted game files, disc images, proprietary Sony BIOS files, generated game C source, or compiled `eboot.bin` binaries. Supply your own legally dumped 21-track **Cool Boarders 2 (USA)** BIN/CUE set to build locally.

---

## What's New in v0.2.1

- **Sustained 60 FPS Stability Fix (`PS5_WORK_CB_REUSE_FIX`):** Fixed a Vulkan command-buffer handle leak in `gpu_vk_renderer.c` where `begin_oneshot()` allocated a new `VkCommandBuffer` from `s_work_pool` on every `gpu_sync()` without freeing previous handles. During longer sessions (such as multi-race Competition runs), resetting tens of thousands of leaked handles slowed both gameplay and CD-DA/SFX audio. The runtime now reuses one persistent `s_work_cb_handle` in O(1) time.
- **Verified on Hardware (21-Minute Competition Soak):** Tested on PlayStation 5 Firmware `13.42` (Y2JB, `kstuff`, ShadowMountPlus, PS5Upload) across multiple Competition rounds and tracks: locked `60.0 fps`, flat Vulkan present times (`0.3-0.9 ms`), zero gameplay audio underruns, and steady full-speed CD-DA playback.
- **Includes All v0.2.0 Features:** Edge-to-edge 16:9 widescreen (`CB2_WS_FRUSTUM_FIX`), native `3840x2160` 4K RADV swapchain, `6x` default internal scaling (`6x`/`8x` override support), GPU xBR + anisotropic texture filtering, 4K FXAA + FidelityFX CAS + bloom, safe PGXP, open-source OpenBIOS, and automatic DualSense support.
- **Updated Clean-Room Release Gate:** `ps5/tools/package-builder-kit.sh` now verifies `s_work_cb_handle` alongside `16:9`/`6x` config, frustum, and 4K RADV object symbols before packaging.

---

## Quick Start (Linux / Windows WSL2)

1. Download **`PS5_CoolBoarders2-BuilderKit-Linux-v0.2.1.zip`** below and extract it.
2. Copy your legally dumped 21-track **Cool Boarders 2 (USA)** BIN/CUE set (`.cue` + Tracks `01` through `21`) into the kit's `disc/` folder.
3. Make sure Ubuntu/WSL2 has the base build tools installed once:

```bash
sudo apt update && sudo apt install -y clang lld llvm python3
```

4. Run the builder:
   - **Windows (WSL2):** Double-click `build.cmd`
   - **Linux / WSL2 terminal:** Run `bash build.sh`
5. Upload the generated `dist/PPSA99396/` folder to `/data/homebrew/PPSA99396` on your PS5 (if upgrading from `v0.1.0` or `v0.2.0`, overwrite `eboot.bin` and `game.toml` while keeping your `disc/` and `userdata/` folders).

---

## Release Artifact Verification

| File | Size | SHA-256 |
| :--- | :--- | :--- |
| `PS5_CoolBoarders2-BuilderKit-Linux-v0.2.1.zip` | `92M` (`96,091,812` bytes) | `c8f092d3a94098d088285bc5a468fd57f24f9486bf6cb2e7d47092ad49735f8d` |

*Clean-Room Audit: Verified 0 copyrighted disc images, 0 generated game C files, and 0 compiled `eboot.bin` binaries inside the archive.*

---

## Credits & Acknowledgments

- **CorrieDivitt & contributors:** [`Cool-Boarders-2-recomp`](https://github.com/CorrieDivitt/Cool-Boarders-2-recomp) (`8bf4ac4`)
- **mstan & contributors:** [`psxrecomp`](https://github.com/mstan/psxrecomp) (`b263b85`)
- **Mihawk-99 & Mesa contributors:** [`PS5_Vulkan`](https://github.com/mihawk-99/PS5_Vulkan) & PS5_Mesa (RADV), platform glue, and PS5 SDL3 drivers
- **John Törnblom & contributors:** [`ps5-payload-dev/sdk`](https://github.com/ps5-payload-dev/sdk)
- **PCSX-Redux authors:** [`OpenBIOS`](https://github.com/grumpycoders/pcsx-redux)
- **SDL contributors:** [`SDL3`](https://github.com/libsdl-org/SDL)

---

## Legal Notice

Distributed strictly for **non-commercial** homebrew use under the **PolyForm Noncommercial License 1.0.0** (upstream `Cool-Boarders-2-recomp` and `psxrecomp`) and MIT/GPL/Zlib component licenses — see `LICENSING.md` and `licenses/` inside the repository and Builder Kit. PlayStation, PS1, PS5, DualSense, and *Cool Boarders 2* are trademarks of Sony Interactive Entertainment Inc., UEP Systems, or their respective owners. This project is an independent, unofficial homebrew effort and is not affiliated with or endorsed by any rights holder. Do not redistribute locally compiled `eboot.bin` or `PPSA99396` packages.
