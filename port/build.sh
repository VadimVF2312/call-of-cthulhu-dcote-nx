#!/usr/bin/env bash
# Builds the port on Linux (or in WSL). The recompiled code in generated/game comes from ../build_nro.sh or the Windows build.
#
#   port/build.sh linux     the Linux executable, for testing
#   port/build.sh switch    the Switch NRO, staged as an SD card folder in switch_sd/
#
#   BUILD_ROOT   where it is built (default ~/cocnx; in WSL keep it off /mnt/c, which is slow)
#   COC_DEPS     local sources of imgui, tomlplusplus, glslang (default $BUILD_ROOT/deps; downloaded when missing)
#   DEVKITPRO    Switch: devkitA64, libnx, switch-sdl2, switch-libexpat, switch-zlib, switch-libzstd
#   COC_NVK      Switch: portlibs folder with mesa's NVK (lib/libvulkan.a, include/vulkan)
#   JOBS         compile jobs (default by free memory: a generated file takes about 1.5 GB)
#   STAGE_GAME   1: also copy the extracted disc from game_files/ into the staged folder (about 3 GB)
set -euo pipefail

PORT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(dirname "$PORT")"
TARGET="${1:-switch}"
BUILD_ROOT="${BUILD_ROOT:-$HOME/cocnx}"
COC_DEPS="${COC_DEPS:-$BUILD_ROOT/deps}"
fail() { echo "error: $*" >&2; exit 1; }

if [ -z "${JOBS:-}" ]; then
    JOBS=$(( $(awk '/^MemAvailable:/ {print $2}' /proc/meminfo) / 1024 / 1500 ))
    [ "$JOBS" -ge 1 ] || JOBS=1
    [ "$JOBS" -le "$(nproc)" ] || JOBS=$(nproc)
fi

args=(-S "$PORT" -B "$BUILD_ROOT/$TARGET" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCOC_DEPS="$COC_DEPS" -DCOC_NVK="${COC_NVK:-}")
case "$TARGET" in
linux) args+=(-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCOC_CODE_OPT=-O1 -DCOC_VERBOSE=ON) ;;
switch)
    export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
    [ -f "$DEVKITPRO/cmake/Switch.cmake" ] || fail "no devkitPro at $DEVKITPRO"
    [ -f "${COC_NVK:-}/lib/libvulkan.a" ] || fail "set COC_NVK to the folder with lib/libvulkan.a"
    args+=(-DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake")
    ;;
*) fail "linux or switch" ;;
esac
cmake "${args[@]}"
ninja -C "$BUILD_ROOT/$TARGET" -j"$JOBS"

if [ "$TARGET" = switch ]; then
    SD="$REPO/switch_sd/switch/callofcthulhu"
    mkdir -p "$SD/game"
    cp "$BUILD_ROOT/switch/callofcthulhu.nro" "$SD/"
    if [ "${STAGE_GAME:-0}" = 1 ]; then cp -ru "$REPO/game_files/." "$SD/game/"; fi
    echo "staged $SD: copy switch_sd/switch to the SD card, the extracted disc into switch/callofcthulhu/game"
fi
