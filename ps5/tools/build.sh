#!/usr/bin/env bash
set -euo pipefail

ps5=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
root=$(dirname "$ps5")
upstream="${CB2_SRC_DIR:-$root/.deps/cb2-upstream}"
vulkan=$(cd -- "${PS5_VULKAN_DIR:-$root/../PS5_Vulkan}" && pwd)
sdl=$(bash "$ps5/tools/setup-sdl.sh")
bash "$ps5/tools/setup-xbrz.sh" >/dev/null
sdk="$vulkan/.deps/native/ps5-payload-sdk"
build="${PS5_BUILD_DIR:-$root/build/game}"
ninja=$(command -v ninja)
python3_bin=$(command -v python3)

export PS5_CLANG=${PS5_CLANG:-$(command -v clang)}
export VULKAN_SDK="$vulkan/.deps/native/radv-release"

python3 "$ps5/tools/apply-ps5-patches.py" "$upstream" "$ps5/src"

mkdir -p "$build"
if [[ ! -f "$build/build.ninja" ]]; then
    cmake -S "$upstream" -B "$build" -G Ninja \
        -DCMAKE_MAKE_PROGRAM="$ninja" \
        -DCMAKE_TOOLCHAIN_FILE="$sdk/toolchain/prospero.cmake" \
        -DCMAKE_PROJECT_CoolBoarders2Recomp_INCLUDE="$ps5/cmake/ps5-cb2.cmake" \
        -DPS5_PORT_DIR="$root" \
        -DPS5_VULKAN_DIR="$vulkan" \
        -DSDL_DIR="$sdl" \
        -DPS5_PAYLOAD_SDK="$sdk" \
        -DPython3_EXECUTABLE="$python3_bin" \
        -DPSX_PYTHON="$python3_bin" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_VERBOSE_MAKEFILE=OFF
fi
"$ninja" -C "$build" "${@:-psx-runtime}"
