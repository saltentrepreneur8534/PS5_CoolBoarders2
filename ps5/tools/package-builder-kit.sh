#!/usr/bin/env bash
# Package a clean-room, non-commercial PS5_CoolBoarders2 Builder Kit ZIP.
# Usage: bash ps5/tools/package-builder-kit.sh VERSION
# Contains ZERO disc images, extracted game executables, generated C, or eboot.bin.
# SPDX-License-Identifier: MIT
set -euo pipefail

version=${1:?usage: package-builder-kit.sh VERSION}
ps5=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
root=$(dirname "$ps5")
upstream="${CB2_SRC_DIR:-$root/.deps/cb2-upstream}"
psx="$upstream/psxrecomp"
vulkan=$(cd -- "${PS5_VULKAN_DIR:-$root/../PS5_Vulkan}" && pwd)
sdk="$vulkan/.deps/native/ps5-payload-sdk"
radv="$vulkan/.deps/native/radv-release"
game_build="${PS5_BUILD_DIR:-$root/build/game}"
dist_app="$root/dist/PPSA99396"

kit_name="PS5_CoolBoarders2-BuilderKit-Linux-v${version}"
stage="$root/build/kit-stage/$kit_name"
out_zip="$root/dist/${kit_name}.zip"

for req in \
    "$psx/recompiler/build/psxrecomp-game" \
    "$psx/tools/prepare_disc.py" \
    "$psx/tools/disc_companion.py" \
    "$psx/tools/psx_chd.py" \
    "$psx/bios/openbios.bin" \
    "$psx/bios/OpenBIOS.LICENSE" \
    "$upstream/seeds/ghidra_funcs.txt" \
    "$upstream/game_options.toml" \
    "$ps5/config/game.toml" \
    "$ps5/config/input.ini" \
    "$ps5/sce_sys/param.json" \
    "$ps5/sce_sys/icon0.png" \
    "$ps5/stubs/libSceMouse_stub.c" \
    "$ps5/tools/link-title.sh" \
    "$ps5/tools/cc-init-array.sh" \
    "$game_build/psx_execution/psx-runtime/profile.h" \
    "$game_build/cb2_ps5.execution.json" \
    "$game_build/libps5_platform.a" \
    "$root/.deps/xbrz-ps5/lib/libxbrz.a" \
    "$game_build/_deps/sdl3-build/libSDL3.a" \
    "$game_build/libpsx_texture_image_decode.a" \
    "$game_build/_deps/psx_libchdr-build/libchdr-static.a" \
    "$game_build/_deps/psx_libchdr-build/deps/lzma-25.01/libchdr-lzma.a" \
    "$game_build/_deps/psx_libchdr-build/deps/miniz-3.1.1/libminiz.a" \
    "$game_build/_deps/psx_libchdr-build/deps/zstd-1.5.7/libzstd.a" \
    "$game_build/_deps/psx_libwebp-build/libwebpdecoder.a" \
    "$radv/lib/libvulkan_radeon.ps5.a" \
    "$vulkan/runtime/libc.prx" \
    "$vulkan/build/host/ps5-native-tool" \
    "$dist_app/mods/bundled"; do
    [[ -e $req ]] || { echo "missing required input: $req" >&2; exit 2; }
done

# Safety check: verify zero non-generated runtime objects depend on generated/
non_gen_deps=$(grep -rl '/generated/' "$game_build/CMakeFiles/psx-runtime.dir" --include='*.o.d' 2>/dev/null | grep -v '/generated/' || true)
if [[ -n "$non_gen_deps" ]]; then
    echo "ERROR: non-generated runtime objects reference generated/:" >&2
    echo "$non_gen_deps" >&2
    exit 2
fi

rm -rf "$stage" "$out_zip"
mkdir -p \
    "$stage/disc" \
    "$stage/tools" \
    "$stage/seeds" \
    "$stage/bios" \
    "$stage/data/assets" \
    "$stage/data/config" \
    "$stage/data/mods" \
    "$stage/include/runtime" \
    "$stage/include/recompiler" \
    "$stage/include/profile" \
    "$stage/prebuilt/runtime" \
    "$stage/prebuilt/libs" \
    "$stage/ps5/tools" \
    "$stage/ps5/stubs" \
    "$stage/ps5/sce_sys" \
    "$stage/toolchain/vulkan/tools" \
    "$stage/toolchain/vulkan/tooling/psbc" \
    "$stage/toolchain/vulkan/vendor/ps5/sdk/stubs" \
    "$stage/toolchain/vulkan/build/host" \
    "$stage/toolchain/vulkan/runtime" \
    "$stage/toolchain/vulkan/.deps/native/radv-release/lib" \
    "$stage/licenses"

# 1. Recompiler host binary, disc preparation tools, seeds, and BIOS metadata (zero game data)
cp "$psx/recompiler/build/psxrecomp-game" "$stage/tools/psxrecomp-game"
cp "$psx/tools/prepare_disc.py" "$psx/tools/disc_companion.py" "$psx/tools/psx_chd.py" "$stage/tools/"
cp "$upstream/seeds/ghidra_funcs.txt" "$stage/seeds/"
cp "$psx/bios/openbios.bin" "$psx/bios/OpenBIOS.LICENSE" "$stage/bios/"
cp "$psx/bios/"*.toml "$stage/bios/" 2>/dev/null || true

# 2. Runtime headers needed to compile user-generated SCUS_943.58_*.c
cp -a "$psx/runtime/include/." "$stage/include/runtime/"
[[ -d "$psx/recompiler/include" ]] && cp -a "$psx/recompiler/include/." "$stage/include/recompiler/"
cp "$game_build/psx_execution/psx-runtime/profile.h" "$stage/include/profile/profile.h"

# 3. Prebuilt PS5 runtime object files (all non-generated .o) & static libraries
(
    cd "$game_build/CMakeFiles/psx-runtime.dir"
    find . -name '*.o' -not -path './generated/*' -print0 | while IFS= read -r -d '' obj; do
        rel="${obj#./}"
        mkdir -p "$stage/prebuilt/runtime/$(dirname "$rel")"
        cp "$obj" "$stage/prebuilt/runtime/$rel"
    done
)
obj_count=$(find "$stage/prebuilt/runtime" -name '*.o' | wc -l)
if (( obj_count < 100 )); then
    echo "ERROR: expected ~183 runtime objects, found $obj_count" >&2
    exit 2
fi

cp "$game_build/libps5_platform.a" "$stage/prebuilt/libs/"
cp "$root/.deps/xbrz-ps5/lib/libxbrz.a" "$stage/prebuilt/libs/"
cp "$game_build/_deps/sdl3-build/libSDL3.a" "$stage/prebuilt/libs/"
cp "$game_build/libpsx_texture_image_decode.a" "$stage/prebuilt/libs/"
cp "$game_build/_deps/psx_libchdr-build/libchdr-static.a" "$stage/prebuilt/libs/"
cp "$game_build/_deps/psx_libchdr-build/deps/lzma-25.01/libchdr-lzma.a" "$stage/prebuilt/libs/"
cp "$game_build/_deps/psx_libchdr-build/deps/miniz-3.1.1/libminiz.a" "$stage/prebuilt/libs/"
cp "$game_build/_deps/psx_libchdr-build/deps/zstd-1.5.7/libzstd.a" "$stage/prebuilt/libs/"
cp "$game_build/_deps/psx_libwebp-build/libwebpdecoder.a" "$stage/prebuilt/libs/"

# 4. Runtime configs, bundled framework/game mods, execution manifest, and icons
cp "$ps5/config/game.toml" "$ps5/config/input.ini" "$upstream/game_options.toml" "$stage/data/config/"
cp "$game_build/cb2_ps5.execution.json" "$stage/data/"
[[ -f "$upstream/assets/psxrecomp.png" ]] && cp "$upstream/assets/psxrecomp.png" "$stage/data/assets/"
cp -a "$dist_app/mods/bundled" "$stage/data/mods/bundled"

# 5. PS5 link tools, stubs & original metadata/icon
cp "$ps5/tools/link-title.sh" "$ps5/tools/cc-init-array.sh" "$stage/ps5/tools/"
cp "$ps5/stubs/libSceMouse_stub.c" "$stage/ps5/stubs/"
cp "$ps5/sce_sys/param.json" "$ps5/sce_sys/icon0.png" "$stage/ps5/sce_sys/"
for f in pic0.dds pic1.dds; do
    [[ -f "$ps5/sce_sys/$f" ]] && cp "$ps5/sce_sys/$f" "$stage/ps5/sce_sys/"
done

# 6. Minimal PS5_Vulkan + RADV + SDK subset needed to compile generated C and sign eboot.bin
cp "$vulkan/LICENSE" "$stage/toolchain/vulkan/"
cp "$vulkan/tools/radv-link.sh" "$stage/toolchain/vulkan/tools/"
cp "$vulkan/tooling/prospero-clang18" "$stage/toolchain/vulkan/tooling/"
cp -a "$vulkan/tooling/native" "$stage/toolchain/vulkan/tooling/native"
cp "$vulkan/tooling/psbc/ps5-pie-unwind.ld" "$stage/toolchain/vulkan/tooling/psbc/"
cp "$vulkan/vendor/ps5/sdk/stubs/agc_canary_link_stub.c" \
   "$vulkan/vendor/ps5/sdk/stubs/agc_driver_canary_link_stub.c" \
   "$stage/toolchain/vulkan/vendor/ps5/sdk/stubs/"
cp "$vulkan/build/host/ps5-native-tool" "$stage/toolchain/vulkan/build/host/"
cp "$vulkan/runtime/libc.prx" "$vulkan/runtime/libc.prx.sha256" "$stage/toolchain/vulkan/runtime/"
cp "$radv/lib/libvulkan_radeon.ps5.a" "$stage/toolchain/vulkan/.deps/native/radv-release/lib/"
[[ -f "$radv/PROVENANCE.txt" ]] && cp "$radv/PROVENANCE.txt" "$stage/toolchain/vulkan/.deps/native/radv-release/"
[[ -d "$radv/include" ]] && cp -a "$radv/include" "$stage/toolchain/vulkan/.deps/native/radv-release/include"
cp -a "$sdk" "$stage/toolchain/sdk"

# Fix unquoted $PIE / $LDSCRIPT in prospero-lld for paths containing spaces
python3 - "$stage/toolchain/sdk/bin/prospero-lld" <<'LLDPY'
import sys
from pathlib import Path
p = Path(sys.argv[1])
s = p.read_text(encoding="utf-8")
old_line = "     -m elf_x86_64 $PIE $LDSCRIPT --eh-frame-hdr \\"
new_line = '     -m elf_x86_64 ${PIE:+"$PIE"} ${LDSCRIPT:+"$LDSCRIPT"} --eh-frame-hdr \\'
if new_line not in s and old_line in s:
    p.write_text(s.replace(old_line, new_line, 1), encoding="utf-8", newline="\n")
LLDPY

# 7. Licenses & Provenance
cp -a "$root/licenses/." "$stage/licenses/"
cp "$root/LICENSE" "$root/LICENSING.md" "$stage/"

provenance="$radv/PROVENANCE.txt"
cat > "$stage/SOURCE.txt" <<SOURCE
PS5_CoolBoarders2 (PPSA99396) - Builder Kit v${version}
Unofficial, non-commercial static recompilation port for PlayStation 5.
Not affiliated with Sony Interactive Entertainment, UEP Systems, or any rights holder.

No copyrighted disc images, extracted game files, generated game C code, proprietary
PS1 BIOS dumps, or compiled eboot.bin binaries are included in this archive.
End users supply their own legally dumped Cool Boarders 2 (USA, SCUS-94358) disc
to build PPSA99396 locally on their own machine.

Source Provenance:
- PS5_CoolBoarders2 (MIT port glue):
  https://github.com/saltentrepreneur8534/PS5_CoolBoarders2
- Cool-Boarders-2-recomp (PolyForm Noncommercial 1.0.0):
  https://github.com/CorrieDivitt/Cool-Boarders-2-recomp
  commit: $(git -C "$upstream" rev-parse HEAD)
- psxrecomp (PolyForm Noncommercial 1.0.0):
  https://github.com/mstan/psxrecomp
  commit: $(git -C "$psx" rev-parse HEAD)
- OpenBIOS (MIT + uC-sdk notices):
  https://github.com/grumpycoders/pcsx-redux
- SDL3 (Zlib, with PS5 drivers):
  https://github.com/libsdl-org/SDL
  tag: $(sed -n 's/^tag=//p' "$ps5/tools/setup-sdl.sh")
- PS5_Mesa / RADV (MIT):
  https://github.com/mihawk-99/PS5_Mesa
  revision: $(sed -n 's/^revision: //p' "$provenance" 2>/dev/null || echo "unknown")
- PS5_Vulkan (GPL-3.0-or-later):
  https://github.com/mihawk-99/PS5_Vulkan
  commit: $(git -C "$vulkan" rev-parse HEAD)
- PS5_PayloadSDK (GPL-3.0-or-later):
  https://github.com/ps5-payload-dev/sdk
  sdk: $(sed -n 's/^sdk: //p' "$provenance" 2>/dev/null || echo "unknown")
SOURCE

cat > "$stage/disc/PUT_COOL_BOARDERS_2_DISC_HERE.txt" <<'DISCREADME'
Copy your legally dumped Cool Boarders 2 (USA, SCUS-94358) files into this folder:
  - Cool Boarders 2 (USA).cue
  - Cool Boarders 2 (USA) (Track 01).bin through Track 21.bin

Then run:
  - Windows (WSL2): double-click build.cmd in the kit root
  - Linux / WSL2:   bash build.sh
DISCREADME

cat > "$stage/README-BUILD.txt" <<'BUILDREADME'
PS5_CoolBoarders2 (PPSA99396) Builder Kit
=========================================

1. Copy your legally dumped Cool Boarders 2 (USA, SCUS-94358) 21-track BIN/CUE
   dump into the disc/ folder next to this file.
2. Run the builder:
   - Windows (WSL2): double-click build.cmd
   - Linux / WSL2:   bash build.sh
3. Upload the generated dist/PPSA99396/ folder to your PS5 at:
   /data/homebrew/PPSA99396
4. Mount and launch PPSA99396 from the PS5 home screen.

Prerequisites on Ubuntu / WSL2:
  sudo apt update && sudo apt install -y clang lld llvm python3

See LICENSING.md and licenses/ for full non-commercial license terms.
BUILDREADME

# 8. User-facing build.sh (Linux & WSL2)
cat > "$stage/build.sh" <<'BUILDSH'
#!/usr/bin/env bash
# PS5_CoolBoarders2 Builder Kit - recompile, link & sign PPSA99396 from your own disc.
# Usage: bash build.sh [/path/to/Cool Boarders 2 (USA).cue | /path/to/disc_dir] [--skip-hash-check]
set -euo pipefail

KIT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
VULKAN="$KIT/toolchain/vulkan"
SDK="$KIT/toolchain/sdk"

DISC_ARG=""
SKIP_HASH=0
for arg in "$@"; do
    case "$arg" in
        --skip-hash-check) SKIP_HASH=1 ;;
        -h|--help)
            echo "Usage: bash build.sh [/path/to/disc.cue | /path/to/disc_dir] [--skip-hash-check]"
            exit 0
            ;;
        *) DISC_ARG="$arg" ;;
    esac
done

# Locate user's Cool Boarders 2 (USA) .cue file
CUE_FILE=""
if [[ -n "$DISC_ARG" ]]; then
    if [[ -f "$DISC_ARG" ]]; then
        CUE_FILE="$DISC_ARG"
    elif [[ -d "$DISC_ARG" ]]; then
        CUE_FILE=$(find "$DISC_ARG" -maxdepth 1 -iname '*.cue' | head -n 1 || true)
    fi
else
    for search_dir in "$KIT/disc" "$KIT" "$PWD/disc" "$PWD"; do
        [[ -d "$search_dir" ]] || continue
        cand=$(find "$search_dir" -maxdepth 1 -iname '*.cue' | head -n 1 || true)
        if [[ -n "$cand" ]]; then
            CUE_FILE="$cand"
            break
        fi
    done
fi

if [[ -z "$CUE_FILE" || ! -f "$CUE_FILE" ]]; then
    echo "ERROR: Cool Boarders 2 (USA) .cue/.bin disc dump not found." >&2
    echo "Copy your 21-track BIN/CUE dump into $KIT/disc/ and run: bash build.sh" >&2
    exit 1
fi
CUE_FILE=$(readlink -f "$CUE_FILE")

# Restore execute bits in case the archive was extracted via Windows Explorer
chmod +x \
    "$KIT/build.sh" \
    "$KIT/tools/psxrecomp-game" \
    "$KIT/ps5/tools/link-title.sh" \
    "$KIT/ps5/tools/cc-init-array.sh" \
    "$VULKAN/tooling/prospero-clang18" \
    "$VULKAN/build/host/ps5-native-tool" \
    "$SDK"/bin/* 2>/dev/null || true

# Host dependency pre-flight check
CLANG=${PS5_CLANG:-$(command -v clang || command -v clang-18 || true)}
LLD=$(command -v ld.lld || command -v ld.lld-18 || true)
if [[ -z "$CLANG" || -z "$LLD" ]] || ! command -v python3 >/dev/null 2>&1; then
    echo "ERROR: Missing required host tools (need clang, lld, llvm, python3)." >&2
    echo "On Ubuntu / WSL2, install them once with:" >&2
    echo "  sudo apt update && sudo apt install -y clang lld llvm python3" >&2
    exit 1
fi
BUILTINS="$("$CLANG" --print-resource-dir)/lib/linux/libclang_rt.builtins-x86_64.a"
if [[ ! -f "$BUILTINS" ]]; then
    echo "ERROR: Missing Clang runtime builtins ($BUILTINS)." >&2
    echo "Install with: sudo apt install -y clang lld llvm" >&2
    exit 1
fi
export PS5_CLANG="$CLANG"
export PS5_PAYLOAD_SDK="$SDK"
LLVM_BINDIR=$("$SDK/bin/prospero-llvm-config" --bindir 2>/dev/null || true)
if [[ -z "$LLVM_BINDIR" || ! -x "$LLVM_BINDIR/ld.lld" || ! -x "$LLVM_BINDIR/llvm-nm" ]]; then
    echo "ERROR: Missing matching LLVM/LLD tools in ${LLVM_BINDIR:-<unknown>} (need ld.lld and llvm-nm matching $CLANG)." >&2
    echo "Install with: sudo apt install -y clang lld llvm" >&2
    exit 1
fi

WORK="$KIT/work"
rm -rf "$WORK"
mkdir -p "$WORK/disc" "$WORK/generated" "$WORK/obj" "$WORK/linkwork"
ln -s "$KIT/seeds" "$WORK/seeds"
ln -s "$KIT/bios" "$WORK/bios"
cp "$KIT/data/config/game.toml" "$WORK/game.toml"

echo "[1/4] Verifying disc & extracting SCUS_943.58..."
PREP_ARGS=(--config "$WORK/game.toml" --project-root "$WORK" --out-dir "$WORK/disc")
(( SKIP_HASH )) && PREP_ARGS+=(--skip-hash-check)
python3 "$KIT/tools/prepare_disc.py" "${PREP_ARGS[@]}" "$CUE_FILE"

if [[ ! -f "$WORK/disc/SCUS_943.58" ]]; then
    echo "ERROR: prepare_disc.py did not extract SCUS_943.58 into $WORK/disc" >&2
    exit 1
fi

echo "[2/4] Statically recompiling SCUS_943.58 -> C..."
"$KIT/tools/psxrecomp-game" --config "$WORK/game.toml" --project-root "$WORK"

GEN_FILES=()
while IFS= read -r -d '' cf; do
    GEN_FILES+=("$cf")
done < <(find "$WORK/generated" -maxdepth 1 -name 'SCUS_943.58_*.c' -print0 | sort -z)
if (( ${#GEN_FILES[@]} < 2 )); then
    echo "ERROR: expected generated SCUS_943.58_*.c files, found ${#GEN_FILES[@]}" >&2
    exit 1
fi

echo "[2.5/4] Applying widescreen 3D frustum clipper fix (func_80020E1C)..."
python3 - "$WORK/generated" <<'PYFRUSTUM'
import pathlib, sys
gen_dir = pathlib.Path(sys.argv[1])
anchor = "    { uint32_t _pgx1 = cpu->gpr[5]; cpu->gpr[3] = (uint32_t)cpu->gpr[5] >> 31;"
inject = (
    "    /* CB2_WS_FRUSTUM_FIX: widen 3D clipper width for active widescreen aspect */\n"
    "    { extern uint32_t cb2_ws_frustum_widen_a1(uint32_t, uint32_t, uint32_t);\n"
    "      cpu->gpr[5] = cb2_ws_frustum_widen_a1(cpu->gpr[5], cpu->gpr[7], cpu->gpr[28]); }\n"
)
patched = False
for cf in sorted(gen_dir.glob("SCUS_943.58_full_*.c")):
    txt = cf.read_text(encoding="utf-8")
    fn_pos = txt.find("void func_80020E1C(CPUState* cpu)")
    if fn_pos == -1:
        continue
    if "CB2_WS_FRUSTUM_FIX" in txt:
        patched = True
        break
    hit_pos = txt.find(anchor, fn_pos)
    if hit_pos == -1 or hit_pos - fn_pos >= 2500:
        raise SystemExit(f"ERROR: func_80020E1C anchor not found in {cf.name}")
    cf.write_text(txt[:hit_pos] + inject + txt[hit_pos:], encoding="utf-8")
    print(f"  patched {cf.name} (CB2_WS_FRUSTUM_FIX)")
    patched = True
    break
if not patched:
    raise SystemExit("ERROR: func_80020E1C not found in generated SCUS_943.58_full_*.c")
PYFRUSTUM

echo "[3/4] Cross-compiling ${#GEN_FILES[@]} generated C files for PS5 Zen 2..."
CFLAGS=(
    --sysroot="$SDK/target"
    -DDEFAULT_DEBUG_PORT=4370
    -DFMT_HEADER_ONLY=1
    -DPS5=1
    -DPSX_BUNDLED_BIOS_PATH=\"bios/openbios.bin\"
    -DPSX_DEFAULT_BIOS_PATH=\"bios/OpenBIOS.BIN\"
    -DPSX_DEFAULT_GAME_CONFIG_PATH=\"game.toml\"
    -DPSX_ENABLE_BLOCK_CYCLES=1
    -DPSX_EXECUTION_PROFILE_CONFIG=\"profile.h\"
    -DPSX_EXPECTED_BIOS_STEM=\"SCPH1001\"
    -DPSX_GL_BATCH_HLE=1
    -DPSX_HAS_GAME_CODEGEN=1
    -DPSX_HAS_GAME_DISPATCH=1
    -DPSX_HAS_SETUP_WIZARD=1
    -DPSX_HAVE_VULKAN=1
    -DPSX_MAX_PLAYERS=2
    -DPSX_MEMCARD_SLOTS=2
    -DPSX_MOD_DEVELOPER_CHANNEL=1
    -DPSX_MOD_SESSION_RESOURCES=0
    -DPSX_NATIVE_BUILD=1
    -DPSX_NATIVE_CAPTURE_JOBS=1
    -DPSX_NATIVE_CPU_SPANS=1
    -DPSX_NATIVE_HOST_PACING=1
    -DPSX_NATIVE_RESIDENT_PREPARATION=1
    -DPSX_NO_DEBUG_TOOLS=1
    -DPSX_SDL3=1
    -DPSX_SHARED_PRESENT_IMAGES=1
    -D_longjmp=longjmp
    -D_setjmp=setjmp
    -I"$KIT/include/runtime"
    -I"$KIT/include/profile"
    -I"$KIT/include/recompiler"
    -I"$WORK/generated"
    -O3 -DNDEBUG -fPIE -g1
    -ffunction-sections -fdata-sections -fno-omit-frame-pointer
    -march=znver2 -fzero-initialized-in-bss -ffp-contract=off -Wno-tautological-compare
)

JOBS=$(nproc 2>/dev/null || echo 4)
pids=()
GEN_OBJS=()
for cf in "${GEN_FILES[@]}"; do
    base=$(basename "$cf")
    obj="$WORK/obj/${base}.o"
    GEN_OBJS+=("$obj")
    sh "$KIT/ps5/tools/cc-init-array.sh" "$SDK/bin/prospero-clang" "${CFLAGS[@]}" -c "$cf" -o "$obj" &
    pids+=("$!")
    if (( ${#pids[@]} >= JOBS )); then
        wait "${pids[0]}"
        pids=("${pids[@]:1}")
    fi
done
for pid in "${pids[@]}"; do
    wait "$pid"
done

echo "[4/4] Linking, signing eboot.bin, & staging dist/PPSA99396..."
RT_OBJS=()
while IFS= read -r -d '' ro; do
    RT_OBJS+=("$ro")
done < <(find "$KIT/prebuilt/runtime" -name '*.o' -print0 | sort -z)

export PS5_DIST_DIR="$KIT/dist"
bash "$KIT/ps5/tools/link-title.sh" \
    "$WORK/linkwork" "$VULKAN" "$SDK" \
    --whole-archive "$KIT/prebuilt/libs/libps5_platform.a" --no-whole-archive \
    "${RT_OBJS[@]}" "${GEN_OBJS[@]}" \
    "$KIT/prebuilt/libs/libchdr-static.a" \
    "$KIT/prebuilt/libs/libpsx_texture_image_decode.a" \
    "$KIT/prebuilt/libs/libSDL3.a" \
    "$KIT/prebuilt/libs/libchdr-lzma.a" \
    "$KIT/prebuilt/libs/libminiz.a" \
    "$KIT/prebuilt/libs/libzstd.a" \
    "$KIT/prebuilt/libs/libwebpdecoder.a" \
    "$KIT/prebuilt/libs/libxbrz.a"

APP="$KIT/dist/PPSA99396"
mkdir -p "$APP/assets" "$APP/bios" "$APP/disc" "$APP/mods" "$APP/saves"
cp -f "$KIT/data/config/game.toml" "$APP/game.toml"
cp -f "$KIT/data/config/input.ini" "$APP/input.ini"
cp -f "$KIT/data/config/game_options.toml" "$APP/game_options.toml"
cp -f "$KIT/data/cb2_ps5.execution.json" "$APP/cb2_ps5.execution.json"
[[ -d "$KIT/data/assets" ]] && cp -a "$KIT/data/assets/." "$APP/assets/"
cp -f "$KIT/bios/openbios.bin" "$APP/bios/openbios.bin"
cp -f "$KIT/bios/OpenBIOS.LICENSE" "$APP/bios/OpenBIOS.LICENSE"
rm -rf "$APP/mods/bundled"
cp -a "$KIT/data/mods/bundled" "$APP/mods/bundled"

# Stage verified disc files (hardlink if same filesystem, else copy)
rm -rf "$APP/disc"
mkdir -p "$APP/disc"
for df in "$WORK/disc"/*; do
    [[ -f "$df" ]] || continue
    bn=$(basename "$df")
    ln "$df" "$APP/disc/$bn" 2>/dev/null || cp -f "$df" "$APP/disc/$bn"
done

echo ""
echo "================================================================"
echo "SUCCESS! Your PS5 Cool Boarders 2 package is ready at:"
echo "  $APP"
echo "Upload the PPSA99396 folder to /data/homebrew/PPSA99396 on PS5."
echo "================================================================"
BUILDSH
chmod +x "$stage/build.sh"

# RELEASE_GATE_V020: fail loudly if stale 4:3 config or unpatched objects slip in
grep -q 'aspect_ratio = "16:9"' "$stage/data/config/game.toml" || {
    echo "ERROR: staged game.toml is missing aspect_ratio = \"16:9\"" >&2; exit 1; }
grep -q 'internal_resolution = "6x"' "$stage/data/config/game.toml" || {
    echo "ERROR: staged game.toml is missing internal_resolution = \"6x\"" >&2; exit 1; }
grep -aFq '[cb2-ws] frustum' "$stage/prebuilt/runtime/psxrecomp/runtime/src/gpu.c.o" || {
    echo "ERROR: staged gpu.c.o is missing CB2_WS_FRUSTUM_FIX" >&2; exit 1; }
grep -aFq '[video] scale=' "$stage/prebuilt/runtime/psxrecomp/runtime/src/main.cpp.o" || {
    echo "ERROR: staged main.cpp.o is missing v0.2.0 video override" >&2; exit 1; }
grep -aFq 'conservative_rast' "$stage/prebuilt/runtime/psxrecomp/runtime/src/gpu_vk_renderer.c.o" || {
    echo "ERROR: staged gpu_vk_renderer.c.o is missing 4K RADV overhaul" >&2; exit 1; }
grep -aFq 's_work_cb_handle' "$stage/prebuilt/runtime/psxrecomp/runtime/src/gpu_vk_renderer.c.o" || {
    echo "ERROR: staged gpu_vk_renderer.c.o is missing PS5_WORK_CB_REUSE_FIX" >&2; exit 1; }
grep -aFq 'PSX_VK_SEAM_PX' "$stage/prebuilt/runtime/psxrecomp/runtime/src/gpu_vk_renderer.c.o" || {
    echo "ERROR: staged gpu_vk_renderer.c.o is missing v0.3.0 seam expansion" >&2; exit 1; }
grep -aFq 'PSX_VK_CONSERVATIVE_RAST' "$stage/prebuilt/runtime/psxrecomp/runtime/src/gpu_vk_renderer.c.o" || {
    echo "ERROR: staged gpu_vk_renderer.c.o is missing v0.3.0 conservative_rast gate" >&2; exit 1; }
grep -aFq 'ps5_xbrz_cache_init' "$stage/prebuilt/runtime/psxrecomp/runtime/src/gpu_vk_renderer.c.o" || {
    echo "ERROR: staged gpu_vk_renderer.c.o is missing v0.3.0 xBRZ atlas hook" >&2; exit 1; }
grep -aFq 'ps5_xbrz_cache_init' "$stage/prebuilt/libs/libps5_platform.a" || {
    echo "ERROR: staged libps5_platform.a is missing ps5_xbrz_cache" >&2; exit 1; }
[[ -f "$stage/prebuilt/libs/libxbrz.a" ]] || {
    echo "ERROR: staged prebuilt/libs/libxbrz.a missing" >&2; exit 1; }
[[ -f "$stage/licenses/xBRZ-License.txt" ]] || {
    echo "ERROR: staged licenses/xBRZ-License.txt missing" >&2; exit 1; }
echo "Release gate PASSED: 16:9/6x + frustum + 4K RADV + v0.3.0 seam/flicker/4x-xBRZ verified"

# 9. Windows WSL2 double-click launcher (space-safe via WSLENV)
cat > "$stage/build.cmd" <<'BUILDCMD'
@echo off
setlocal
set "KIT_WIN=%~dp0"
if "%KIT_WIN:~-1%"=="\" set "KIT_WIN=%KIT_WIN:~0,-1%"
set "WSLENV=KIT_WIN/up"
echo Launching PS5_CoolBoarders2 Builder Kit via WSL2...
wsl bash -lc "cd \"\$KIT_WIN\" && bash ./build.sh"
set "RC=%ERRORLEVEL%"
echo.
if %RC% neq 0 (
    echo Build failed with exit code %RC%.
)
pause
exit /b %RC%
BUILDCMD
# Convert build.cmd to CRLF for Windows cmd.exe
python3 - "$stage/build.cmd" <<'CRLFPY'
import pathlib, sys
p = pathlib.Path(sys.argv[1])
p.write_bytes(p.read_text(encoding="utf-8").replace("\r\n", "\n").replace("\n", "\r\n").encode("utf-8"))
CRLFPY

# 10. Create ZIP archive
mkdir -p "$root/dist"
python3 - "$root/build/kit-stage" "$kit_name" "$out_zip" <<'ZIPPY'
import os, pathlib, stat, sys, zipfile

stage_parent = pathlib.Path(sys.argv[1])
kit_name = sys.argv[2]
out_zip = pathlib.Path(sys.argv[3])
kit_root = stage_parent / kit_name

with zipfile.ZipFile(out_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
    for dirpath, dirnames, filenames in os.walk(kit_root, followlinks=True):
        dirnames.sort()
        filenames.sort()
        dp = pathlib.Path(dirpath)
        rel_dir = dp.relative_to(stage_parent).as_posix() + "/"
        di = zipfile.ZipInfo(rel_dir)
        di.external_attr = (0o40755 << 16) | 0x10
        zf.writestr(di, b"")
        for fn in filenames:
            fp = dp / fn
            if not fp.is_file():
                continue
            st = fp.stat()
            rel = fp.relative_to(stage_parent).as_posix()
            zi = zipfile.ZipInfo(rel)
            zi.compress_type = zipfile.ZIP_DEFLATED
            zi.external_attr = (stat.S_IMODE(st.st_mode) | stat.S_IFREG) << 16
            with open(fp, "rb") as fh:
                zf.writestr(zi, fh.read())
ZIPPY
printf '==> Packaged clean-room Builder Kit: %s (%s)\n' "$out_zip" "$(du -h "$out_zip" | cut -f1)"
