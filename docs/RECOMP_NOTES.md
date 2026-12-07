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

## 2. Static survey of the executables (2026-12-07)

Tools: `tools/nsod_mips.py` (our R3000A decoder/disassembler: all MIPS I, COP0, GTE) and `tools/nsod_survey.py`
(`--bios --hw --gte --strings --census`). Run them on copies made with `nsod_disc.py dump` outside the repo.
"Function" below means a `jal` target (no symbols on the disc). Names of Sony library functions are inferred from
behaviour and debug strings, not from a signature database (none built yet).

### Boot program `SLUS_004.35`
- Banner string at 0x80032F68: "Quick'n'Dirty Video / Game booter (C) 1998" (Core Design). Version string
  `USA update.. 14/9/98`. Main at 0x80010E9C references the two FMV paths, a language menu ("Select your
  language", "Spanish/Italian selected") and `cdrom:\NINJA.EXE;1`.
- Linked libraries (from their debug strings and functions): libgpu (`ResetGraph`, `DrawOTag`, `LoadImage`...,
  0x80013B38-0x80017010), libcd including `CdSearchFile`/`CdRead` (0x800172C4-0x8001A0A0), libpress/MDEC
  (`MDEC_in_sync`, `MDEC_out_sync`, 0x8001B8AC-0x8001BC14), libspu (0x8001ED94-0x8001F028), libetc, libapi.
- **Starts the game with BIOS `LoadExec` (A0:51)**, stub 0x80013234, single caller 0x80010F7C. For us: the boot
  program becomes "play two movies, then switch to NINJA.EXE's recompiled image"; it can even be replaced by
  native code (FFmpeg for the STR movies) since it is a 330 KB movie player.
- BIOS calls (28 stubs): setjmp, strcmp, A0:18, memcpy, InitHeap, printf, FlushCache, GPU_cw, LoadExec,
  _96_init, _96_remove, DeliverEvent, Open/Close/Enable/DisableEvent, InitPad, StartPad, StopPad, B0:15,
  ReturnFromException, ResetEntryInt, HookEntryInt, puts, ChangeClearPad, SysEnqIntRP, SysDeqIntRP,
  ChangeClearRCnt.

### Game program `NINJA.EXE`
- Entry 0x80057BB8 is a standard C start-up (clears BSS, `InitHeap`, sets `sp`), as is the boot program's.
- Layout (from where the I/O pointer tables are used): **game code 0x80010000 - ~0x80057BB8, Sony libraries
  ~0x80057BB8 - 0x80061000**, data after (strings from 0x8006A2B0, I/O pointer tables 0x800685BC-0x80069AF0).
  753 `jal` targets, 130 `jalr` (indirect calls: function pointers, module calls).
- **No hardware access from game code.** The game's code only touches the scratchpad (0x1F800000-0x1F8003E8,
  17 functions). Every I/O register address is a data word in a library pointer table, used only by library
  functions:
  | Device | Registers | Used by functions |
  |---|---|---|
  | GPU GP0/GP1 + DMA2 (GPU) + DMA6 (OTC) | 1F801810/14, 1F8010A0-A8, 1F8010E0-E8 | 0x80058B44-0x80059DC0 (libgpu core) |
  | IRQ, DMA control | 1F801070/74, 1F8010F0/F4 | 0x80059F84, 0x8005A07C, 0x8005D5AC |
  | VSync (GPUSTAT + root counter 1) | 1F801814, 1F801110 | 0x8005ADA4 |
  | Pad/card SIO | 1F801040 | 0x8005B2DC |
  | CD-ROM + DMA3 | 1F801800-03, 1F8010B0-B8 | 0x8005DD0C-0x8005EF2C (libcd) |
  | SPU + DMA4 | 1F801C00, 1F8010C0-C8 | 0x8005CA4C-0x8005F8F8 (libspu) |
  - **No MDEC** in NINJA.EXE (no 1F801820): no movies once the game runs.
  - So the native boundary is the Sony library calls, as on the PS2 ports, and the GPU boundary is libgpu's
    DMA/GP0 functions (the game builds primitives and ordering tables in RAM; to confirm in the spike).
- BIOS calls (33 stubs): setjmp, strcmp, A0:18, strlen, toupper, memcpy, A0:2E, rand, srand, InitHeap, printf,
  FlushCache, GPU_cw, _bu_init, _96_remove, DeliverEvent, OpenEvent, CloseEvent, TestEvent, EnableEvent,
  DisableEvent, InitPad, StartPad, ReturnFromException, ResetEntryInt, HookEntryInt, puts, InitCard, StartCard,
  ChangeClearPad, SysEnqIntRP, SysDeqIntRP, ChangeClearRCnt. No BIOS file I/O (FileOpen etc.), no LoadExec.
  Plus `syscall` (Enter/ExitCriticalSection) in the library.
- **Saving: none found.** No `bu00:` string, no BIOS file functions, no "memory card"/"save" text. InitCard and
  StartCard are called once from the system init at 0x800514DC (probably the pad library's card part). The
  high-score table may live in RAM only. Unverified: confirm by running.
- GTE: 601 COP2 instructions in 42 functions, inline in the game's code (not only libgte): rtps 52, rtpt 5,
  mvmva 17, ncds 8, nclip 2, avsz3 1, op 1, plus 111 ctc2 / 111 mtc2 / 103 mfc2 / 61 cfc2 / 39 lwc2 / 53 swc2.
  (A few undecodable COP2 words are data in the text section.) So the GTE must be exact for these commands.
- Strings show the European build's languages (FR/DE/ES/IT) in the USA executable.

### Level code modules (the overlays)
- Each `/WADS/<level>.WAD` is an archive: `u32 count, u32 data size`, then `count` entries of
  `{u32 size, u32 offset, char name[56]}` from offset 8; data starts after the directory (0x788 for 30 entries).
  Entries `test.LNF/POS/PTS/POL/ATR/INF/IN2/ANM/PNM/PBB/PNR/PPF/ARF/BON/OMP/OIN/NEM/TPP/TDP/HMP/HRW/CMP/UMP/UMR/
  UML/SPR/SPC/TAI` plus **`<level>.bin` (code) and `<level>.rel` (relocations)**: all 20 WADs have one module
  (FRONT.WAD's is `delfront`), from 2,912 bytes (tunnel) to 119,820 (cave).
- Loader chain in NINJA.EXE: level load 0x8001D75C loads the WAD into memory (0x800554C0 -> file reader
  0x800552E4, which allocates with a bump allocator, pointer at gp+14320, and reads with libcd), then
  0x800511AC(name): finds `<name>.bin` and `<name>.rel` inside the loaded WAD (0x800554F8 looks names up),
  relocates (0x80019FB0), **`FlushCache`** (0x80051218), calls the module's entry at offset 0
  (0x800514B8) with a0 = 0x8006D58C, then frees the .rel (0x80051600).
- Relocation format (read from 0x80019FB0): words until 0xFFFFFFFF; offset = word & ~3, type = word & 3:
  0 = 32-bit word += base; 1 = HI16 (remembers the `lui`); 2 = LO16 (next word is the addend; the pending HI16 is
  fixed with carry); 3 = J/JAL target field += (base & 0x0FFFFFFF) >> 2. Modules are linked at 0.
  beach.rel: 3,715 relocations (1,896 word, 792 HI16, 849 LO16, 178 J/JAL).
- Module entry (beach.bin offset 0): `printf(...)`, then stores `module + 0x340` (its export table) at a0, i.e.
  0x8006D58C, the pointer the dispatcher 0x80051254 reads through gp+13020: the game calls module function n
  (0-18) indirectly ("module function %d not supported as yet" otherwise), from 14 call sites.
  The module calls the game with plain absolute `jal` (not relocated; e.g. `jal 0x80057CD0`, printf).
- **For a static recompiler this is the friendly case:** the code is on the disc, not generated; the `.rel` lists
  exactly which immediates and words are addresses. Each module can be recompiled once, at link address 0, with
  every relocated constant emitted as `module_base + k`, so the C++ is correct whatever base the bump allocator
  gives. Calls into the game are direct; calls into the module are through the export table (indirect, resolved
  by a lookup of `address - module_base`). Unknown: whether any data in the WAD other than the module holds code
  pointers.
- Self-modifying code: the only code writes found are this relocation (followed by FlushCache). The library's
  other FlushCache callers (0x8005DACC-0x8005DC6C) are the pad/card start-up patching the BIOS, which a native
  library does not need. No evidence of generated code; not proven absent.

### CD use during play
- Music is CD-DA, driven by the game's own small driver (state at 0x80019D20): 0x80019690(track, ...) starts a
  track (callers: stage complete 0x8001A6DC, game over 0x8002BC34, 0x80048928, 0x8004C250); a per-frame
  function 0x80019928 issues CdlPause (9), CdlSeekP (0x16), CdlPlay (3) and polls CdlGetlocP (0x11) through the
  non-blocking control call 0x8005C478; a ready callback 0x80019664 catches the end of a track (interrupt 4,
  DataEnd).
- 0x800195D4(mode) switches the drive between audio mode (2: CdlSetmode 0x0E, ready callback) and data mode (1).
  The file reader calls it with 1 before every read: **reading a file stops the music**, so data is loaded at
  level/scene start, not streamed during play (consistent with the per-level files). The 43 tracks: which number
  is played where is still to read from the track table.
- File reads: libcd (`CdControl` 0x8005C6DC with Setloc/Setmode/GetTN, `CdRead` 0x8005BAC8, `CdReadSync`
  0x8005BBD8, `VSync` 0x8005ADA4); the game finds files itself from the ISO directory (`CD001` check at
  0x8005BEB4). For a native port: answer `CdRead` of LBA n with sectors from the .bin, and the CD-DA commands with
  the native mixer playing tracks 2-44 from the .bin (no XA in game).

### Still unknown after step 2
- Exact names of the library functions (no PsyQ signature set yet): those above are named by behaviour.
- Whether rendering relies on GPU readback (StoreImage/VRAM-to-CPU) or direct GP0 writes in game code (no
  direct I/O seen, so only through libgpu calls; which calls, to see in the spike).
- Timing: VSync callbacks and root counters are used (ChangeClearRCnt, 0x8005ADA4); whether game logic is tied to
  vsync count or measures time is to see in the spike.
- Formats of the WAD members, JIZ, PPA, PAK.
