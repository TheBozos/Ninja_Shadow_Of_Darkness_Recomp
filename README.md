<img src="docs/branding/nsod_banner.png" alt="Ninja: Shadow of Darkness, native PC port by The Bozos" width="100%">

<div align="center">

# Ninja_Shadow_Of_Darkness_Recomp

**A native PC port of *Ninja: Shadow of Darkness* (NTSC-U, `SLUS-00435`), made by statically recompiling the game's PlayStation code (R3000A and GTE) to C++. Windows and Linux.**<br>
Built on [BozoEngine](https://github.com/TheBozos/BozoEngine)'s PS1 target, The Bozos' own toolchain: the game's code lifted to C++, the libraries it calls (libcd, libgpu, libspu, the pad, the memory card, the movies) answered by native code.

![Platform](https://img.shields.io/badge/platform-Windows%20%7C%20Linux-1b8cff)
![Compiler](https://img.shields.io/badge/compiler-GCC-1b8cff)
![Based on](https://img.shields.io/badge/based%20on-BozoEngine%20PS1-17a35b)
![Status](https://img.shields.io/badge/status-every%20level%20runs-e0a020)

</div>

> [!IMPORTANT]
> No game files are included: no executable, level module, movie, music or code generated from them.
> You need **your own copy** of the USA release, PS1 ID **`SLUS-00435`** (a .bin/.cue image with all 44 tracks).
> The port is built against that disc's two executables, and the build checks them:
>
> | File | SHA-1 |
> |---|---|
> | `SLUS_004.35` (the boot program) | `b1ff5c3613b305ac67681331b7dbf6420b091195` |
> | `NINJA.EXE` (the game) | `2cdc31de1dfbb26332c03cd08300ca8dbb7ef2b6` |

## Status

**Every level runs (2026-12-07), and the first one was played by hand (2026-12-08).** All 18 levels were started
and run for 3,000 frames each, headless, without a fault; the bosses' arenas (the hell1 dragon, the hell2 monster,
hell3), the shop and the end sequence's credits were reached and checked from their pictures. In a window, with a
PS4 controller, the movies, the title, the forest level to its end, the shop and the start of the cemetery were
played (15 minutes, no fault) and judged to work well. The rest of the game has not been played through by hand,
and no boss was fought: [docs/RECOMP_NOTES.md](docs/RECOMP_NOTES.md) says what was checked and what was not.

What runs natively:
- the boot as on the console: the boot program plays the publisher's logo and the opening movie (MDEC video with XA
  sound, skippable), then starts NINJA.EXE;
- the game's 19 level modules, lifted with their relocations and loaded as the game loads them;
- the picture: libgpu's driver answered natively and drawn by BozoEngine's OpenGL renderer, at the window's
  resolution (the console's software picture is kept for checking);
- the sound: libspu's voices and the CD-DA music (tracks 2-44), heard and judged right on the forest level;
- the pad, from the PC's keyboard or gamepad;
- memory card saves (the shop's SAVE GAME, the title's LOAD GAME) on a card image, and save states.

What the PC adds:
- **The picture at the window's resolution**, with anti-aliasing and texture options.
- **Widescreen**: the 3D widened to 16:9 and culled for it; the HUD at the screen's edges, the menus centred.
- **The window's options** (F2): the Video tab, a Cheats tab (infinite health, lives, items and money), save states
  and Exit to desktop.
- **The same in the game's menus**: the pause menu and the front end's OPTIONS menu gain VIDEO, CHEATS and EXIT TO
  DESKTOP, drawn in the game's font and colours and steered with the pad.
- **Save states**: F5 saves, F7 loads, F6 picks the slot.

Next:
- **Played by a person** from the cemetery to the end, with the bosses fought.
- The port's own menu rows in the game's other languages (they are English in every language today).
- A **release** with a launcher, for Windows and Linux.

## Screenshots

None in the repository: the port's rule is that nothing from the game is committed, pictures included. Build it from
your own disc to see it.

## Goal

A fully playable *Ninja: Shadow of Darkness* as a native executable on Windows and Linux, from the opening movie to the
end sequence. Accuracy first: the console's picture, sound and timing by default, the PC's options (widescreen,
resolution, anti-aliasing) on top, each off or as the console unless chosen.

## How it works

```
disc (your .cue) ──► tools/nsod_disc.py ──► SHA-1 check; SLUS_004.35, NINJA.EXE and the level modules from WADS/*.WAD
                                   │
     tools/nsod_lift_modules.py ──► each module's relocations and entry points
                                   │
   bozo-recomp --profile r3000a / r3000a-module (+ port/natives*.txt) ──► C++ in a scratch folder
                                   │
              CMakeLists.txt ──► BozoEngine's PS1 runtime + generated code + port/ ──► nsod (headless or window)
```

- `tools/build_port.sh` runs the whole chain. bozo-recomp is BozoEngine's recompiler; its R3000A profile lifts a PS-X
  EXE or a relocatable code module to C++, one function per guest function.
- `port/natives.txt`, `port/natives_boot.txt` and `port/natives_modules.txt` list the guest functions answered by
  native code: libcd, libgpu's driver table, VSync, libspu, the pause and OPTIONS menus' drawing.
- `port/nsod_main.cpp` binds them and is the runner (headless and window); `port/nsod_menu.cpp` is the port's menu
  pages and the cheats.
- `src/` is the first spike, a standalone runtime the engine's PS1 target was checked against; it stays as the
  reference (`tools/build_spike.sh`, `tests/check_spike.sh`).
- Nothing derived from the disc is committed: the lift and the builds go to a scratch folder outside the repository.

## Requirements

- Windows 10/11 with [MSYS2](https://www.msys2.org/) (UCRT64), or a 64-bit Linux (built and tested on Ubuntu 26.04)
- CMake 3.20+, Ninja, GCC 13+ with C++20, Python 3
- [BozoEngine](https://github.com/TheBozos/BozoEngine) 0.7.46 or later (0.7.39 was the first with the PS1 target;
  0.7.40 builds it on Linux too; 0.7.42 draws sprites larger than 1x without lines along their edges; 0.7.43 makes texture smoothing smooth distant 3D; 0.7.45 keeps it from averaging in the neighbouring textures of a page; 0.7.46 removes a hairline it still left along distant floors), fetched by the build from the pin. The window build also needs its SDL3 and Dear ImGui sources
  (`FETCHCONTENT_SOURCE_DIR_SDL3` / `FETCHCONTENT_SOURCE_DIR_IMGUI`, or the network)
- Your own `SLUS-00435` disc image, .bin/.cue (check the hashes above)

## Play (the release)

No release yet. Build it as below.

## Build and run

```bash
git clone https://github.com/TheBozos/Ninja_Shadow_Of_Darkness_Recomp.git
cd Ninja_Shadow_Of_Darkness_Recomp
export NSOD_SCRATCH=/path/to/scratch   # the lift and the builds
tools/build_port.sh --window "/path/to/Ninja - Shadow of Darkness (USA).cue"
```

The window build is `<scratch>/port/build-window/nsod.exe` (`nsod` on Linux); without `--window`,
`<scratch>/port/build/nsod.exe` is the headless runner. `NSOD_SCRATCH` defaults to `nsod-scratch` beside the repository.

BozoEngine comes from its releases, as for the other ports: `cmake/bozo_engine.json` pins one by version and
SHA-256 (0.7.46), and the build fetches it into `BozoEngine/` (only when the pin changes;
`cmake -P cmake/bozo_engine_fetch.cmake` does it on its own). An engine bump is a newer release's version and hash
there. To build on a BozoEngine checkout instead (engine work not released yet), set `BOZO_ENGINE=<checkout>`.

```
nsod <cue> [--window] [--hidden] [--mute] [--soft-picture] [--widescreen] [--no-intro] [--memcard FILE | --no-memcard]
           [--wav FILE] [--out DIR] [--frames N] [--save-at N FILE] [--load-state FILE]
```

- `--window` shows the game; `--hidden` runs the window without showing it; `--no-intro` starts NINJA.EXE directly,
  without the movies.
- In a shown window the memory card is `memcard1.mcd` in the working folder, beside `video.ini`; save states go to
  the user folder's `states/`.
- Headless, each frame's record (RAM, GTE, picture and sound digests) is written for the tests. The `PS1_*` debug
  switches (`PS1_PAD`, `PS1_PNG`, `PS1_WATCH`, `PS1_POKE`, ...) are described in BozoEngine's `docs/ps1-target.md`.

Tests: `tests/check_port.sh "<cue>"` runs the menu and level scenarios and compares them with
`tests/port_baseline_*.txt`; `tests/level_sweep.sh` starts every level and plays each for 30 s.

### Windows

The scripts run in an MSYS2 **UCRT64** shell (or Git Bash with MSYS2 installed), with MSYS2's GCC:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,python} git
```

### Linux

The same scripts, with the system's GCC. The window build compiles SDL3 from its source, which needs the X11 or
Wayland, OpenGL and audio development files; on Debian or Ubuntu:

```bash
sudo apt install build-essential cmake ninja-build pkg-config python3 libx11-dev libxext-dev libxrandr-dev \
  libxcursor-dev libxi-dev libxss-dev libxtst-dev libxfixes-dev libxkbcommon-dev libwayland-dev libdecor-0-dev \
  libegl-dev libgl-dev libpipewire-0.3-dev libpulse-dev libasound2-dev libudev-dev
```

## Disc facts

- `SYSTEM.CNF`: `BOOT = cdrom:\slus_004.35;1`, `TCB = 4`, `EVENT = 16`, `STACK = 0x801ffff0`.
- Two executables, both linked with Sony's 1997 libraries: `SLUS_004.35` (the boot program: plays `FMV/LOGO.FMV` and
  `FMV/USA.FMV`, then starts NINJA.EXE through the BIOS's LoadExec) and `NINJA.EXE` (the game, entry `0x80057BB8`).
- Track 1 is the data (ISO 9660 with CD-XA); tracks 2-44 are the CD-DA music.
- The levels are `WADS/*.WAD`, each holding a relocatable code module for its level; the movies are STR v2 (MDEC
  video, XA-ADPCM sound). [docs/RECOMP_NOTES.md](docs/RECOMP_NOTES.md) has the details.

## Repository layout

| Path | What |
|---|---|
| `BozoEngine/` | the engine (MIT): the release `cmake/bozo_engine.json` pins, fetched, not committed |
| `port/` | the port: the natives lists, the runner and the window (`nsod_main.cpp`), the menus and cheats (`app/`: icon, manifest, version) |
| `tools/` | the build, the disc reader, the modules' relocation reader, the survey and lift scripts of the spike |
| `tests/` | the port's and the spike's checks, their baselines, the level sweep |
| `src/` | the first spike's runtime, kept as the reference |
| `cmake/` | the engine pin and its fetch |
| `docs/` | recompilation notes, the proof-of-concept report, branding (`docs/branding/make_logo.py`) |

## Credits

The Bozos (boubou666, Arzaroth). The logo is The Bozos' clown as a masked ninja under a red crescent moon, drawn by
`docs/branding/make_logo.py` on BozoEngine's logo tool: generic shapes only, no game art.

## Legal

This project contains no code or data from the game. You must own the game to use it. *Ninja: Shadow of Darkness* is a
trademark of its respective owners; this project is not affiliated with or endorsed by them. MIT licence, see
[LICENSE](LICENSE).
