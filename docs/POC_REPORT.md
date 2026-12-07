# PS1 native-port proof of concept: report (2026-12-07)

Game: Ninja: Shadow of Darkness (PS1, USA, SLUS-00435). Question: how hard is a PS1 recomp done the way we do
PS2 recomps, and is this game a good first candidate? Evidence and method are in `RECOMP_NOTES.md` sections 1-4.
Everything was done in this folder in one working session: about 3,100 lines of our own code (Python tools,
C++ runtime and GTE), clean room (psx-spx only), no BIOS, no game data in the repository.

## What worked
- **Static recompilation of the R3000A is the easy part.** A decoder plus lifter of about 800 lines (module lifter included) handles
  everything. It lifted all of `NINJA.EXE` (1,080 functions, 76k instructions) and all 19 relocatable level
  modules (2,058 functions, 170k instructions).
- **The load-delay slot is a non-issue for this game.** There are 0 hazards in 14,771 executable loads and 0 in
  the modules. It is checked on every emit.
- **Relocatable level modules are tractable.** They are lifted once at offset 0 with relocation-aware constants,
  then recognised at run time by identity words wherever the game loads them.
- **The game runs headless and deterministically** through:
  - boot and interrupts;
  - CD file loading;
  - the front-end module;
  - a 3D scene (~1,000 polygons a frame, ~5,000 GTE ops a frame);
  - the title menu;
  - a memory-card check;
  - scripted menu input.

  Per-frame hashes and GPU packet dumps are recorded, and there is a 600-frame regression baseline.
- **The BIOS is small enough to answer natively.** About 45 calls, no BIOS image. libcd was replaced at the
  function level.

## What did not work (yet), or is unproven
- **No level loaded.** After the menu the game waits on its own CD-audio driver. The spike's CD-DA model never
  advances the play position and never sends drive reports. This is a known, bounded fix.
- **Nothing is drawn.** GPU packets are recorded, not rasterised. The PS1 GPU renderer (VRAM, CLUTs,
  semi-transparency, texture pages) is the largest missing piece and was not attempted.
- **GTE exactness is unverified.** All commands are implemented from psx-spx, but without a reference we only
  know the GTE is deterministic, not correct. Wrong GTE maths shows up as geometry errors, so it can only be
  judged once frames are drawn.
- **Audio** (SPU, CD-DA, XA in the boot FMVs) is not attempted. Timing is checkpoint-paced, not cycle-based.
- **Control flow that doesn't nest like C++ calls.** This game jumps from callees into their callers' epilogues
  and loops, and adjusts `ra` in delay slots. It is solved generically: every return records its target, and a
  mismatch unwinds to the frame that expects it. Other PS1 games will have more of this; the mechanism is general.

## Difficulty estimate (calibrated)
| Piece | Estimate | Basis |
|---|---|---|
| CPU lifting, modules, control-flow quirks | **small** | done in the spike; reaching the menu needed 5 generic lifter rules |
| PS1 kernel/BIOS, pad, libcd, DMA | **small** | done in the spike at spike quality |
| CD-DA / CD timing model to load levels | **small to medium** | the blocking point is identified |
| GTE exactness | **unknown** | no reference yet; needs drawn frames or hardware test results to judge |
| PS1 GPU renderer (VRAM, CLUT, semi-transparency, mask, texture windows) | **large** | the main new work; BozoEngine has no equivalent |
| SPU on BozoEngine's mixer, CD-DA, XA/STR boot FMVs | **medium** | the mixer is already SPU-style; FFmpeg has STR/MDEC |
| Whole game playable, end to end | **large** | GPU renderer plus audio plus unknown per-level quirks in 18 unexecuted modules |

Overall: a PS1 recomp is **easier than a PS2 recomp on the CPU side** (one simple CPU, no VUs, no threads, a tiny
BIOS) and **comparable on graphics**: a new GPU renderer is required either way.

## What BozoEngine could reuse, and what would be new
- **Reuse:**
  - the recompiler's control-flow core and function discovery (about 75%);
  - the function table with overrides and modules;
  - the "run guest code to a checkpoint, then deliver events" runtime structure;
  - the app/window/input/settings/present stack;
  - the mixer (already SPU-style ADPCM/ADSR);
  - FFmpeg for the boot movies.
- **New target pieces:**
  - an R3000A decoder profile with the GTE;
  - the PS1 memory map (KSEG0, 2 MB RAM plus the scratchpad);
  - PS-X EXE and relocatable-module loading;
  - the return-target mechanism for non-local returns;
  - a PS1 kernel (events, IRQ callbacks, card and pad);
  - native libcd and CD-DA;
  - the libspu front end;
  - **the PS1 GPU renderer**.
- **Open design question:** a second "machine" inside BozoEngine, or a sibling engine sharing its app, render and
  audio folders.

## Is this game a good first candidate?
**Yes, with one caveat.**
- **In favour:**
  - one executable plus a clean relocatable-module scheme;
  - no threads;
  - no MDEC in the game itself (only the boot movies);
  - GTE use concentrated in 42 game functions;
  - CD reads stop the music (no streaming during play);
  - no saving code found beyond a card check;
  - 0 load-delay hazards;
  - the front end already runs.
- **Caveat:** its graphics are a full 3D textured renderer from the first scene, so the first visible result
  needs most of the GPU renderer and a correct GTE. There is no 2D-only stage to grow into.

## Recommendation
**Continue with this game as an experiment for two more bounded milestones, then decide on a real PS1 target.**
1. Model the CD-DA play position and the drive's reports, so a level loads and its module runs.
2. Add a headless software rasteriser for GP0 into a VRAM model, writing frames to PNG in scratch (no window), so
   the GTE and the rendering can be judged against expectations from frames that are actually drawn.

These answer the two "unknown or large" items (GTE exactness, GPU renderer scope) cheaply before committing to
engine integration. If both come out clean, build the real PS1 target with this game as its first title. If
the GPU work looks much larger than estimated, stop here: the CPU side is proven either way.

## Update after the two milestones (2026-12-07)
Both milestones from the recommendation are done (`RECOMP_NOTES.md` sections 5 and 6).
1. **CD-DA drive model**: the game leaves the menu, loads the forest level, runs its module and plays it. Input
   reaches gameplay.
2. **Headless rasteriser**: the loading picture, the 3D front end, the menu and the forest level with its HUD are
   drawn recognisably and coherently.

The two "unknown or large" items now read:
- **GTE**: no visible error in the front end or in a level. Bit-exactness is still unproven.
- **GPU renderer**: its semantics are done in a 450-line software rasteriser. The large remaining piece is a
  production renderer in BozoEngine (accelerated, upscaled, paced), not understanding the PS1 GPU.

By the recommendation's own rule ("if both come out clean, build the real PS1 target with this game first"),
the next decision is the team's: build the PS1 target.
