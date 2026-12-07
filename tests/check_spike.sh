#!/usr/bin/env bash
# Regression check for the headless spike: run 600 frames with no input and compare the per-frame record
# (RAM / scratchpad / GTE hashes, GP0 counts, GTE op count, the running function) with tests/spike_baseline_600.txt.
# The baseline holds hashes and counts only, no game data. It changes whenever the lifted code's checkpoints move
# (the frame clock counts checkpoints), so after a deliberate lifter or timing change, refresh it with --update.
# usage: tests/check_spike.sh ["<path to .cue>"] [--update]
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
scratch="${NSOD_SCRATCH:-/d/BozoScratch/nsod}"
cue="$here/Ninja - Shadow of Darkness (USA).cue"
update=0
for a in "$@"; do
  case "$a" in
    --update) update=1 ;;
    *) cue="$a" ;;
  esac
done
export TEMP="$(cygpath -w "$scratch/tmp")" TMP="$(cygpath -w "$scratch/tmp")"
out="$scratch/check"
mkdir -p "$out"
"$scratch/build/nsod-spike.exe" "$cue" "$out" 600 > /dev/null 2>&1 || { echo "spike run failed (see $out/log.txt)"; exit 1; }
grep '^frame' "$out/frames.txt" | awk '$2%10==0 || $2==201 || $2==451' > "$out/sample.txt"
if [ "$update" = 1 ]; then
  cp "$out/sample.txt" "$here/tests/spike_baseline_600.txt"
  echo "baseline updated"
  exit 0
fi
if diff -q "$here/tests/spike_baseline_600.txt" "$out/sample.txt" > /dev/null; then
  echo "spike matches the baseline (600 frames)"
else
  echo "spike differs from the baseline:"
  diff "$here/tests/spike_baseline_600.txt" "$out/sample.txt" | head -10
  exit 1
fi
