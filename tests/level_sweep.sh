#!/usr/bin/env bash
# Starts a new game at each level and runs it headless: each level's module must load and run without a fatal error
# and without reaching a GPU register. Writes per-level logs, records and PNGs to scratch only (no game data here).
#
# How a level is chosen: the front end (the delfront module, loaded at 0x00128380) keeps the level a new game starts
# at in its variable at 0x801345BC; New Game clears it, then copies it to the game's start level (0x8006BA30) at
# frame 787. PS1_POKE writes it at frame 780, between the two. Levels (NINJA.EXE's table at 0x80060944):
#   0 forest  1 cemetary  2 monesext  3 monesint  4 hell1  5 catacomb  6 cloud1  7 cloud2  8 beach  9 hell2
#   10 mountain  11 mount2  12 icywild  13 tunnel  14 cave  15 hell3  16 endseq  17 shop
# Once a level is under way (frame 1600, past most opening cut-scenes; beach's flight ends near 1750), the pad
# plays it for 30 s: six rounds of running, a jump, turns, three hits, a throw and a step back (Up runs, Left/Right
# turn, Down steps back, Cross jumps, Square hits, Circle throws). A PNG every 300 frames from 1600.
# usage: tests/level_sweep.sh [FRAMES] [LEVEL...]   (default 3400 frames, every level)
set -uo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
scratch="${NSOD_SCRATCH:-$here/../nsod-scratch}"
cue="${NSOD_CUE:-$here/Ninja - Shadow of Darkness (USA).cue}"
frames="${1:-3400}"
shift || true
levels=("$@")
[ ${#levels[@]} -eq 0 ] && levels=(0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17)
. "$here/tools/host.sh"   # exe, python; Windows: MSYS2 on PATH, TEMP in scratch
# through the menus to New Game (as tests/check_port.sh's level scenario)
pad="440-444:0008,600-604:0008,640-644:4000,680-684:0008,720-724:4000,760-764:0008"
for c in 0 1 2 3 4 5; do o=$((1600 + 300*c))
  pad="$pad,$o-$((o+119)):0010,$((o+40))-$((o+43)):4000,$((o+120))-$((o+149)):0020,$((o+150))-$((o+209)):0010"
  pad="$pad,$((o+160))-$((o+163)):8000,$((o+175))-$((o+178)):8000,$((o+190))-$((o+193)):8000,$((o+215))-$((o+218)):2000"
  pad="$pad,$((o+225))-$((o+274)):0080,$((o+275))-$((o+299)):0040"
done
pngs=$(seq -s, 1600 300 "$frames")
fail=0
for n in "${levels[@]}"; do
  out="$scratch/check/levels/L$n"
  rm -rf "$out"; mkdir -p "$out"
  PS1_POKE="780:801345bc=$(printf %x "$n")" PS1_PNG="$pngs" PS1_PAD="$pad" \
    "$scratch/port/build/nsod$exe" "$cue" --no-intro --out "$out" --frames "$frames" > "$out/stdout.txt" 2>&1
  code=$?
  modules=$(grep -o "module [a-z0-9]* recognised" "$out/log.txt" | awk '{print $2}' | tr '\n' ' ')
  last=$(tail -1 "$out/log.txt")
  if [ $code -ne 0 ] || ! echo "$last" | grep -q "stopped: code 0 after $frames frames" || ! echo "$last" | grep -q "; 0 GPU register accesses"; then
    echo "L$n: FAILED (exit $code; modules: $modules) $last"; fail=1
  else
    echo "L$n: ran $frames frames (modules: $modules)"
  fi
done
exit $fail
