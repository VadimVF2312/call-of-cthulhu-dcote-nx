#!/usr/bin/env bash
# Builds callofcthulhu.nro from your own copy of the game, on Linux or in WSL (build_nro.bat runs this from Windows).
#
#   ./build_nro.sh <game>            <game>: the disc's extracted folder, or its .iso
#   ./build_nro.sh <game> --files    also copies the extracted folder's files (3 GB) beside the NRO
#   ./build_nro.sh <game> --release TAG   build, then create or update the GitHub release
#   ./build_nro.sh                   again, once default.xbe is in assets/
#
# The result is switch_sd/switch/callofcthulhu/, to copy into /switch on the SD card.
#
# Environment:
#   DEVKITPRO    devkitPro with devkitA64, libnx and the portlibs below (default /opt/devkitpro)
#   COC_NVK      folder with mesa's NVK for the Switch: lib/libvulkan.a and include/vulkan (see README.md)
#   BUILD_ROOT   where it is built (default ~/cocnx; about 3 GB)
#   JOBS         compile jobs (default by free memory)
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT"
export BUILD_ROOT="${BUILD_ROOT:-$HOME/cocnx}" DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
fail() { echo "error: $*" >&2; exit 1; }

GAME= FILES=0 RELEASE=
while [ $# -gt 0 ]; do
    case "$1" in
    --files) FILES=1; shift ;;
    --release) [ $# -ge 2 ] || fail "--release needs a tag"; RELEASE="$2"; shift 2 ;;
    --release=*) RELEASE="${1#--release=}"; [ -n "$RELEASE" ] || fail "--release needs a tag"; shift ;;
    -h|--help) sed -n '2,18s/^# \{0,1\}//p' "$0"; exit 0 ;;
    -*) fail "unknown option $1" ;;
    *) [ -z "$GAME" ] || fail "one game folder or .iso, not two"; GAME="$1"; shift ;;
    esac
done
[ -z "$GAME" ] || [ -e "$GAME" ] || fail "there is no $GAME"
[ "$FILES" = 0 ] || [ -d "$GAME" ] || fail "--files needs the extracted folder"

echo "[1/5] Tools"
missing=
for t in git cmake ninja python3; do command -v "$t" >/dev/null || missing="$missing $t"; done
[ -z "$missing" ] || fail "missing:$missing. On Debian/Ubuntu: sudo apt install git cmake ninja-build python3 g++"
command -v c++ >/dev/null || command -v clang++ >/dev/null || fail "no C++ compiler. On Debian/Ubuntu: sudo apt install g++"
[ -z "$RELEASE" ] || command -v gh >/dev/null || fail "--release needs gh (GitHub CLI)"
[ -f "$DEVKITPRO/cmake/Switch.cmake" ] && [ -x "$DEVKITPRO/devkitA64/bin/aarch64-none-elf-g++" ] ||
    fail "no devkitPro for the Switch at $DEVKITPRO. See https://devkitpro.org/wiki/Getting_Started, then: sudo dkp-pacman -S switch-dev switch-sdl2 switch-libexpat switch-zlib switch-libzstd"
for l in SDL2 expat z zstd; do
    [ -f "$DEVKITPRO/portlibs/switch/lib/lib$l.a" ] ||
        fail "devkitPro lacks lib$l.a: sudo dkp-pacman -S switch-sdl2 switch-libexpat switch-zlib switch-libzstd"
done
[ -f "${COC_NVK:-}/lib/libvulkan.a" ] && [ -d "$COC_NVK/include/vulkan" ] ||
    fail "set COC_NVK to the folder with NVK's lib/libvulkan.a and include/vulkan (README.md, \"NVK\")"

echo "[2/5] Game"
if [ -n "$GAME" ]; then
    # assets/ may be a link to the game's own folder: write only what is not there
    if [ -f assets/default.xbe ]; then python3 -I tools/get_xbe.py "$GAME" "$BUILD_ROOT/default.xbe"
    else python3 -I tools/get_xbe.py "$GAME" assets/default.xbe; fi
elif [ ! -f assets/default.xbe ]; then
    fail "name your copy of the game: ./build_nro.sh <extracted folder or .iso>"
fi
python3 -I tools/get_xbe.py assets "$BUILD_ROOT/default.xbe"

echo "[3/5] SDK and recompiler"
bash tools/get_sdk.sh
cmake -S tools/recomp -B "$BUILD_ROOT/recomp" -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
ninja -C "$BUILD_ROOT/recomp"

echo "[4/5] Recompiling default.xbe to C++"
stamp=generated/game/nro.stamp
now="$(cat assets/default.xbe config/game.toml sdk/xdk/*/*.toml "$BUILD_ROOT/recomp/xbe_recomp" | sha1sum)"
if [ -f generated/game/x86_func_mapping.cpp ] && [ "$(cat $stamp 2>/dev/null)" = "$now" ]; then
    echo "up to date"
else
    rm -f $stamp
    mkdir -p generated/game
    "$BUILD_ROOT/recomp/xbe_recomp" config/game.toml --xdk sdk/xdk
    echo "$now" > $stamp
fi

echo "[5/5] NRO (10 minutes or more the first time)"
bash port/build.sh switch
SD="$ROOT/switch_sd/switch/callofcthulhu"
if [ "$FILES" = 1 ]; then cp -ru "$GAME/." "$SD/game/"; fi
echo
echo "Done: $SD/callofcthulhu.nro"
echo "Copy switch_sd/switch to the SD card. The disc's files belong in /switch/callofcthulhu/game."
if [ -n "$RELEASE" ]; then
    echo
    echo "Publishing GitHub release $RELEASE:"
    bash "$ROOT/tools/release_nro.sh" "$RELEASE"
fi
