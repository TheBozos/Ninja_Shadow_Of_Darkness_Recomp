#!/usr/bin/env bash
# Build the port: lift the boot program (SLUS_004.35), NINJA.EXE and the level modules from the player's disc (outside
# the repository) with bozo-recomp's R3000A profile (BozoEngine's PS1 lifter), then configure and build this project
# against BozoEngine.
# usage: tools/build_port.sh [--window] ["<path to .cue>"]
#   NSOD_SCRATCH  scratch root, outside the repository (default nsod-scratch beside it): port/gen (the lift),
#                 port/build or port/build-window
#   BOZO_ENGINE   a BozoEngine checkout of master; unset, the release cmake/bozo_engine.json pins, fetched into
#                 BozoEngine/
# Windows (MSYS2 UCRT64) or Linux (tools/host.sh).
# output: <scratch>/port/build/nsod[.exe] (headless) or <scratch>/port/build-window/nsod[.exe]; bozo-recomp is built first
# in <scratch>/port/recomp
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
window=OFF
cue="$here/Ninja - Shadow of Darkness (USA).cue"
for a in "$@"; do
  case "$a" in
    --window) window=ON ;;
    *) cue="$a" ;;
  esac
done
scratch="${NSOD_SCRATCH:-$here/../nsod-scratch}"
engine="${BOZO_ENGINE:-}"
. "$here/tools/host.sh"   # exe, python; Windows: MSYS2 on PATH, TEMP in scratch
gen="$scratch/port/gen"
build="$scratch/port/build"; [ "$window" = ON ] && build="$scratch/port/build-window"
mkdir -p "$scratch/tmp" "$gen/mod" "$gen/boot" "$build"
if [ -z "$engine" ]; then
  cmake -DBOZO_ENGINE_DOWNLOADS="$scratch" -P "$here/cmake/bozo_engine_fetch.cmake"
  engine="$here/BozoEngine"
fi
"$python" "$here/tools/nsod_disc.py" "$cue" exe > /dev/null   # SHA-1 check of both executables
"$python" "$here/tools/nsod_disc.py" "$cue" dump NINJA.EXE "$scratch/ninja.exe" > /dev/null
"$python" "$here/tools/nsod_disc.py" "$cue" dump SLUS_004.35 "$scratch/slus.exe" > /dev/null
"$python" "$here/tools/nsod_disc.py" "$cue" wadmods "$scratch/wadmods" > /dev/null
# bozo-recomp's build is the engine tree's: another tree (BOZO_ENGINE changed) configures it afresh
fresh=
cache="$scratch/port/recomp/CMakeCache.txt"
if [ -f "$cache" ] && ! grep -qx "CMAKE_HOME_DIRECTORY:INTERNAL=$(cd "$engine" && { pwd -W 2>/dev/null || pwd; })" "$cache"; then fresh=--fresh; fi
cmake $fresh -S "$engine" -B "$scratch/port/recomp" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBOZO_BUILD_TOOLS=OFF \
  -DBUILD_TESTING=OFF > /dev/null
cmake --build "$scratch/port/recomp" --target bozo-recomp > /dev/null
recomp="$scratch/port/recomp/recompiler/bozo-recomp$exe"
"$python" "$here/tools/nsod_lift_modules.py" "$scratch/wadmods" "$gen/mod" "$recomp" "$here/port/natives_modules.txt" \
  > "$gen/lift_modules.txt"
"$recomp" --profile r3000a "$scratch/ninja.exe" "$gen" --prefix game --files 8 \
  --externals "$here/port/natives.txt" --calls "$gen"/mod/*.calls --pointers "$gen"/mod/*.pointers > "$gen/lift.txt"
tail -3 "$gen/lift.txt"
"$recomp" --profile r3000a "$scratch/slus.exe" "$gen/boot" --prefix boot --namespace boot --files 2 \
  --externals "$here/port/natives_boot.txt" > "$gen/boot/lift.txt"
head -1 "$gen/boot/lift.txt"
cmake -S "$here" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DNSOD_GEN_DIR="$gen" -DBOZO_ENGINE_DIR="$engine" -DNSOD_WINDOW=$window \
  ${FETCHCONTENT_SOURCE_DIR_SDL3:+-DFETCHCONTENT_SOURCE_DIR_SDL3="$FETCHCONTENT_SOURCE_DIR_SDL3"} \
  ${FETCHCONTENT_SOURCE_DIR_IMGUI:+-DFETCHCONTENT_SOURCE_DIR_IMGUI="$FETCHCONTENT_SOURCE_DIR_IMGUI"} > "$build/configure.txt"
cmake --build "$build" --target nsod
echo "built $build/nsod$exe"
