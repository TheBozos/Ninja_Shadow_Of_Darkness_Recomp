#!/usr/bin/env bash
# Regression check for the port (tools/build_port.sh), headless. Two scenarios, each compared with a baseline of
# per-frame records (RAM / scratchpad / GTE / picture memory hashes, primitive counts, GTE op count, the running
# function): hashes and counts only, no game data. Each run must also reach no GPU register (libgpu's driver is
# answered natively).
#   menu  - 600 frames, no input: boot, front end, 3D scene, title menu       tests/port_baseline_menu.txt
#   level - 1500 frames, scripted pad: through the menus into the forest level tests/port_baseline_level.txt
# A deliberate runtime or lifter change moves the baselines: refresh them with --update.
# usage: tests/check_port.sh ["<path to .cue>"] [--update]
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
scratch="${NSOD_SCRATCH:-$here/../nsod-scratch}"
cue="$here/Ninja - Shadow of Darkness (USA).cue"
update=0
for a in "$@"; do
  case "$a" in
    --update) update=1 ;;
    *) cue="$a" ;;
  esac
done
. "$here/tools/host.sh"   # exe, python; Windows: MSYS2 on PATH, TEMP in scratch
# Start on the title, then Start / Cross through the menus (the new-game choice lands around frame 790)
LEVEL_PAD="440-444:0008,600-604:0008,640-644:4000,680-684:0008,720-724:4000,760-764:0008"
fail=0

scenario() { # name frames baseline pad
  local name="$1" frames="$2" base="$here/tests/$3" pad="$4" out="$scratch/check/port_$1"
  mkdir -p "$out"
  PS1_PAD="$pad" "$scratch/port/build/nsod$exe" "$cue" --no-intro --out "$out" --frames "$frames" > /dev/null 2>&1 \
    || { echo "$name: run failed (see $out/log.txt)"; fail=1; return; }
  if ! tail -1 "$out/log.txt" | grep -q "; 0 GPU register accesses"; then
    echo "$name: GPU registers reached (see $out/log.txt)"; fail=1
  fi
  grep '^frame' "$out/frames.txt" | awk '$2%10==0 || $2==201 || $2==451' > "$out/sample.txt"
  if [ "$update" = 1 ]; then
    cp "$out/sample.txt" "$base"
    echo "$name: baseline updated"
  elif diff -q "$base" "$out/sample.txt" > /dev/null; then
    echo "$name: matches the baseline ($frames frames)"
  else
    echo "$name: differs from the baseline:"
    diff "$base" "$out/sample.txt" | head -6 || true
    fail=1
  fi
}

scenario menu 600 port_baseline_menu.txt ""
scenario level 1500 port_baseline_level.txt "$LEVEL_PAD"
exit $fail
