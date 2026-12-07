#!/usr/bin/env bash
# Build the headless spike: lift NINJA.EXE (read from the disc, outside the repo), compile, link.
# usage: tools/build_spike.sh "<path to .cue>"      output: D:/BozoScratch/nsod/build/nsod-spike.exe
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
cue="${1:-$here/Ninja - Shadow of Darkness (USA).cue}"
scratch="${NSOD_SCRATCH:-/d/BozoScratch/nsod}"
export TEMP="$(cygpath -w "$scratch/tmp")" TMP="$(cygpath -w "$scratch/tmp")"
export PATH=/c/msys64/ucrt64/bin:$PATH
mkdir -p "$scratch/tmp" "$scratch/gen" "$scratch/build/obj"
python "$here/tools/nsod_disc.py" "$cue" exe > /dev/null   # SHA-1 check of both executables
python "$here/tools/nsod_disc.py" "$cue" dump NINJA.EXE "$scratch/ninja.exe" > /dev/null
python "$here/tools/nsod_disc.py" "$cue" wadmods "$scratch/wadmods" > /dev/null
mkdir -p "$scratch/gen/mod"
for b in "$scratch"/wadmods/*.bin; do
  n="$(basename "${b%.bin}")"
  python "$here/tools/nsod_lift_module.py" "$n" "$b" "${b%.bin}.rel" "$scratch/gen/mod"
done
python "$here/tools/nsod_lift.py" "$scratch/ninja.exe" "$scratch/gen" --prefix game --files 8 --externals "$here/src/overrides.txt"   --calls "$scratch"/gen/mod/*.calls
CXX="g++ -std=c++20 -O1 -g0 -fno-strict-aliasing -fwrapv -w -I$here/src -I$scratch/gen"
pids=()
for f in "$scratch"/gen/game_*.cpp "$scratch"/gen/mod/*.cpp "$here"/src/*.cpp; do
  o="$scratch/build/obj/$(basename "${f%.cpp}").o"
  if [ ! -f "$o" ] || [ "$f" -nt "$o" ] || [ "$here/src/rt.h" -nt "$o" ]; then
    $CXX -c "$f" -o "$o" & pids+=($!)
  fi
done
for p in "${pids[@]}"; do wait "$p"; done
g++ -o "$scratch/build/nsod-spike.exe" "$scratch"/build/obj/*.o -static -Wl,--stack,268435456
echo "built $scratch/build/nsod-spike.exe"
