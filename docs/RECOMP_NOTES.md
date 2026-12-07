# Ninja: Shadow of Darkness (PS1, USA, SLUS-00435): recomp notes

Proof of concept: how hard is a native PS1 port in the BozoEngine way, and is this game a good first candidate?
Nothing here is game data: addresses, sizes, hashes and observations only. Every claim says how it was found.

Tool: `tools/nsod_disc.py <cue> tracks|ls|exe|sectors|dump` (read-only; `dump` refuses to write inside the repo).
Local analysis copies live in `D:\BozoScratch\nsod\` (regenerable, never committed).

## 1. Disc survey (2026-12-07)

### Tracks (`nsod_disc.py tracks`)
- Track 1: `MODE2/2352`, 50,183 sectors (LBA 0-50182), ISO 9660 with CD-XA records.
- Tracks 2-44: 43 CD-DA tracks, 257,063 sectors (about 57 min), each with a 2 s pregap (INDEX 00/01 in the .cue).
  - Tracks 2-24 are short (10-44 s); tracks 25-44 are long (1:02 to 4:15).
  - **Hypothesis, not verified:** 2-24 are jingles/stingers (shop, level end, death), 25-44 the level music.
    Check in step 2: which libcd calls (CdlPlay / CdlSetloc on an audio LBA, CdlSetmode with CD-DA bit) NINJA.EXE
    makes and which track numbers it passes.

### Files (`nsod_disc.py ls`) - 102,300,972 bytes in files
| Folder | Files | What (from names, sizes and first bytes; formats not yet decoded) |
|---|---|---|
| `/SYSTEM.CNF` | 1 | `BOOT = cdrom:\slus_004.35;1`, `TCB = 4`, `EVENT = 16`, `STACK = 0x801ffff0` |
| `/SLUS_004.35` | 1 | PS-X EXE, the boot loader (see below) |
| `/NINJA.EXE` | 1 | PS-X EXE, the game proper (see below) |
| `/FMV/` | 2 | `LOGO.FMV` (9.0 MB), `USA.FMV` (50.8 MB): Sony STR movies, see below |
| `/WADS/` | 20 | one `.WAD` per level/area (187-828 KB); **contain MIPS code** (see overlays) |
| `/CUTSEQ/` | 15 | cut-sequence `.WAD`s per level |
| `/DELCOMBO/` | 20 | `.JIZ` per level (236 KB-1 MB) |
| `/PPA/` | 20 | `.PPA` per level |
| `/LOADPICS/` | 21+2 | loading screens `.PAK`, plus `JIBBER3.RAW` (512 KB) / `JIBBER3.CLT` (512 B, a CLUT) |
| `/JOYS/` | 5 | 8,320-byte `.DAT` per level (probably recorded pad input / demo; unverified) |

Level names (from file names): BEACH, CATACOMB, CAVE, CEMETARY, CLOUD1, CLOUD2, ENDSEQ, FOREST, FRONT (front end),
HELL1-3, ICYWILD, MONESEXT, MONESINT, MOUNT2, MOUNTAIN, SHOP, TUNNEL.

### Sector census (`nsod_disc.py sectors`)
- 46,369 mode-2 form-1 data sectors, 169 form-1 with submode 0 (directory/system area), 4 empty form-2.
- 3,641 form-2 **XA audio** sectors, all inside the two FMV files (LOGO 551, USA 3,090). No standalone XA audio files.
- The FMV video sectors are form-1 sectors with the data submode bit (not the video bit) whose user data starts
  `60 01 01 80` = STR chunk header (status 0x0160, type 0x8001), version 2 (word at +0x18):
  LOGO.FMV 320x240, USA.FMV 320x176. So: **standard MDEC STR v2 video with interleaved XA-ADPCM audio**.

### The two executables (`nsod_disc.py exe`, header layout from psx-spx "CDROM File Formats / PS-X EXE")
| | `SLUS_004.35` (boot) | `NINJA.EXE` (game) |
|---|---|---|
| LBA / file size | 431 / 331,776 | 23 / 835,584 |
| text address / size | 0x80010000 / 0x50800 | 0x80010000 / 0xCB800 |
| entry point | 0x80012308 | 0x80057BB8 |
| gp, data, bss in header | 0 | 0 |
| stack | 0x801FFFF0 | 0x801FFFF0 |
| SHA-1 | `b1ff5c3613b305ac67681331b7dbf6420b091195` | `2cdc31de1dfbb26332c03cd08300ca8dbb7ef2b6` |

Both SHA-1s are checked by `nsod_disc.py exe` (exit 2 on mismatch).

- **Two-stage boot.** Strings in `SLUS_004.35` (offsets in the file): `\FMV\LOGO.FMV;1` (0x236A4),
  `\FMV\USA.FMV;1` (0x236B4), `Loading file 'cdrom:\NINJA.EXE;1'` (0x236C4), `cdrom:\NINJA.EXE;1` (0x236E8).
  So the boot program plays the two movies and then loads and runs NINJA.EXE at the same address (0x80010000),
  replacing itself. How (BIOS `LoadExec`/`Load`+`Exec`, or its own reader) is to be confirmed in step 2. For a
  static recomp both are ordinary static programs: two recompiled images, and the "exec" becomes a native switch.
- Both carry the libraries' banner `Library Programs (c) 1993-1997 Sony Computer Entertainment Inc.` (PsyQ/libs
  of 1997), statically linked.
- `NINJA.EXE` string at 0x5AAB8: the programmers' credit (names not quoted here). Developer: Core Design, published by Eidos
  (public knowledge, not from the disc). German strings (`VERBLEIBENDE NINJAS %d`) are present: the language tables
  of the European build remain in the USA executable.

### Code overlays: yes (strong evidence, mechanism not yet traced)
- Every `/WADS/*.WAD` holds MIPS code: counting aligned `jr ra` words (0x03E00008) gives 7 (TUNNEL) to 196
  (ICYWILD) per file; the hits sit in one contiguous block near the end (BEACH: file offsets 0x91278-0xA1214).
- The `jal` targets inside those blocks point to 0x80000xxx-0x8005xxxx, i.e. into NINJA.EXE's text
  (0x80010000-0x800DB800) and low RAM: the code is linked against NINJA.EXE. It is per-level overlay code.
- WAD header: word 0 = 0x1E/0x1F, word 1 = a size slightly under the file size, word 2 = 0x3C, then the name
  `test.LNF` (ASCII at +0x10). Not decoded further yet.
- No other folder had `jr ra` hits above 3 (FMV skipped).
- Consequence: the recompiler must also translate **20 overlay code blocks**, each linked at a load address still
  to find (step 2: the loader in NINJA.EXE, where it puts the block, whether it relocates it). Whether different
  overlays share one address (as usual) decides how calls into the overlay region are dispatched.

### Not yet known (step 2)
- Overlay load address, relocation, and how NINJA.EXE calls into it.
- Which BIOS calls (A0/B0/C0) and library functions each executable uses.
- Who starts and stops the CD-DA tracks (libcd `CdPlay`/`CdControl(CdlPlay)`), and whether the game streams data
  from the disc during play (the per-level files suggest load-at-level-start; unverified).
- Formats of WAD/JIZ/PPA/PAK.
- Self-modifying or generated code.
