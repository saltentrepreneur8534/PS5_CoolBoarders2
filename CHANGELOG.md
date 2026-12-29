# Changelog

All notable changes to **PS5_CoolBoarders2** (`PPSA99396`) are documented in this file.

## [0.3.0] - 2026-12-29

Motion flicker elimination, geometry seam tightening, and Zen 2 4x xBRZ 1.9 2D/UI upscaling for **Cool Boarders 2 (USA, SCUS-94358)** on PlayStation 5.

### Added
- **Zen 2 4x xBRZ 1.9 Texture Cache (`ps5/src/ps5_xbrz_cache.c`, `ps5/tools/setup-xbrz.sh`, `licenses/xBRZ-License.txt`):** Async 4-thread Zen 2 xBRZ 1.9 (ABGR8888) upscaler backed by a persistent `4096x4096` Vulkan RGBA8 atlas (`set = 0, binding = 1`) for 2D menus, HUD, fonts, and icons. Includes 16x16 VRAM generation tracking, 1-px RGB border dilation into transparent texels (zero dark alpha haloing), mixed-STP fallback, and a mutation churn guard so worker CPU settles near `~0%` after course load.
- **Explicit 2D/3D Filtering Split (`geo_tex.frag`, `gpu_vk_renderer.c`):** Packs an explicit `is_2d` / `is_xbrz` flag into `a_raw` (zero vertex-stride change) so 2D UI routes through the 4x xBRZ cache while 3D slopes, boarders, and props stay locked on shimmer-free anisotropic filtering even when PGXP `a_q` drops out.
- **Area-Gated Vulkan Seam Expansion (`gpu_vk_renderer.c`):** Ported mitre-clamped `vk_seam_expand()` (`0.28` native px default, `PSX_VK_SEAM_PX` override) for opaque 3D terrain/half-pipe triangles with barycentric UV/RGB/`q` extrapolation to seal subdivided snow T-junctions without bloating tiny character triangles.
- **Automated Patcher & Release Gate (`#13`):** Added `ps5/patches/v0.3.0-flicker-seam-xbrz.patch` and idempotent section `#13` to `ps5/tools/apply-ps5-patches.py`, wired `setup-xbrz.sh` into `ps5/tools/build.sh`, and bundled `libxbrz.a` + `xBRZ-License.txt` with `v0.3.0` object verification in `ps5/tools/package-builder-kit.sh`.

### Fixed
- **3D Slope & Character Motion Flicker (`geo_tex.frag`, `gpu_vk_renderer.c`):** Eliminated the `0.5 -> 1.0` nearest-neighbor dead zone in `u_filter == 3`, replaced integer-snapping anisotropic minification with a fixed 4-tap continuous bilinear-tapped `aniso_bilerp`, and gated hardware conservative rasterization off by default (`PSX_VK_CONSERVATIVE_RAST=1` opt-in) to stop grazing sliver flashes on rotating character and object models.
- **Present Pass Shimmer (`present.frag`):** Suppressed CAS sharpening on FXAA-detected edges (`(1.0 - edge_blend)` delta weighting) and tightened the alpine snow bloom threshold (`0.86`, lower gain) so bright moving slopes stay clean at 4K.

---

## [0.2.1] - 2026-12-28

Extended-session performance and audio stability fix for **Cool Boarders 2 (USA, SCUS-94358)** on PlayStation 5.

### Fixed
- **Vulkan Work Command-Buffer Leak (`PS5_WORK_CB_REUSE_FIX`):** Reused one persistent `VkCommandBuffer` (`s_work_cb_handle`) in `gpu_vk_renderer.c` instead of calling `vkAllocateCommandBuffers()` on every `gpu_sync()` without freeing handles, and reset `s_work_pool` with flag `0` instead of `VK_COMMAND_POOL_RESET_RELEASE_RESOURCES_BIT`. Eliminates progressive slowdown and CD-DA/SFX audio stuttering during extended gameplay (such as multi-race Competition sessions).

### Added
- **Automated Patcher & Release Gate:** Added section `#12` (`PS5_WORK_CB_REUSE_FIX`) to `ps5/tools/apply-ps5-patches.py` (verified idempotent on fresh and repeat passes) and added a `s_work_cb_handle` object verification check to `ps5/tools/package-builder-kit.sh`.

### Verified On Hardware
- Tested across a continuous 21-minute multi-race Competition session on PlayStation 5 (Firmware 13.42, Y2JB + `kstuff` + ShadowMountPlus + PS5Upload): locked `60.0 fps`, flat Vulkan present times (`0.3-0.9 ms`), steady guest frame times (`8.0-11.2 ms`), zero gameplay audio underruns, and full-speed CD-DA streaming (`+375` sectors per 5s).

---

## [0.2.0] - 2026-12-27

Native 4K RADV visual overhaul and edge-to-edge 16:9 widescreen release for **Cool Boarders 2 (USA, SCUS-94358)**.

### Added
- **4K RADV Visual Overhaul (`ps5/patches/v0.2.0-4k-radv-overhaul.patch`):** Native `3840x2160` Vulkan swapchain with `6x` internal resolution scaling by default (`6x`/`8x` overrides in `main.cpp`), GPU xBR + anisotropic texture filtering (`geo_tex.frag`), RDNA 2 conservative rasterization (`gpu_vk_renderer.c`), 4K FXAA + FidelityFX CAS sharpening + bloom (`present.frag`), and FMV chroma smoothing.
- **Updated Showcase Config (`ps5/config/game.toml`):** Enabled `internal_resolution = "6x"`, `aspect_ratio = "16:9"`, `texture_filtering = "xbr"`, `antialiasing = true`, `fmv_chroma_smoothing = true`, `geometry_correction = true`, `perspective_texturing = true`, `pgxp_cpu_mode = true` (with `pgxp_depth_buffer = false` and `pgxp_seam = "off"`), `disc_speed = "8x"`, and `fast_boot = true`.
- **Self-Contained Patch Pipeline (`ps5/tools/apply-ps5-patches.py`):** Added section `#10` (`CB2_WS_FRUSTUM_FIX`) and section `#11` (`v0.2.0-4k-radv-overhaul.patch`), verified with 0-diff parity against a clean upstream checkout.
- **Clean-Room Builder Kit Parity & Release Gate (`ps5/tools/package-builder-kit.sh`):** Added post-codegen frustum patching (`[2.5/4]`) for freshly generated `SCUS_943.58_full_*.c` shards plus `RELEASE_GATE_V020` checks verifying `16:9`/`6x` `game.toml` and patched runtime objects before packaging.

### Fixed
- **16:9 Vertical Clipping Bars (`CB2_WS_FRUSTUM_FIX`):** Widened Cool Boarders 2's 3D frustum clipper initializer (`SCUS_943.58` `func_80020E1C` -> `0x800502CC` / `0x800502D0`) and synced live aspect toggles inside `gpu_ws_configure()` in `gpu.c`, eliminating the vertical void strips at `12.5%` and `87.5%` screen width across all nine 3D gameplay modes while preserving 4:3 pillarboxing for FMV and 2D screens.
- **PS5 Widescreen & Scale Gating (`main.cpp`):** Bypassed the desktop `!ws_offered` 4:3 clamp on PS5 and enabled `6x`/`8x` internal resolution decoding.

### Verified On Hardware
- Tested on PlayStation 5 (Firmware 13.42, Y2JB + `kstuff` + ShadowMountPlus + PS5Upload) from a fresh clean-room `v0.2.0` Builder Kit install: confirmed `3840x2160` swapchain, `scale=6x`, `aspect=16:9`, `texfilter=3`, `geom=1`, `persp=1`, automatic 4:3 FMV pillarboxing, and edge-to-edge 16:9 3D gameplay with zero side clipping.

---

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
