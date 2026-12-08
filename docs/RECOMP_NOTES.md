# Ninja: Shadow of Darkness (PS1, USA, SLUS-00435): recomp notes

Proof of concept: how hard is a native PS1 port in the BozoEngine way, and is this game a good first candidate?
Nothing here is game data: addresses, sizes, hashes and observations only. Every claim says how it was found.

Tool: `tools/nsod_disc.py <cue> tracks|ls|exe|sectors|dump` (read-only; `dump` refuses to write inside the repo).
Local analysis copies live in a scratch folder outside the repository (`NSOD_SCRATCH`; regenerable, never
committed).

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

## 3. What BozoEngine could carry for an R3000A target (2026-12-07)

Read (not edited): `D:\TMB_Recomp\BozoEngine`, version 0.7.8, commit cd3a257 (2026-12-06). Recompiler 3,705
lines, runtime ~38,000.

### Load-delay rule: measured first, because it shapes the emitter
`R3000A` loads (and mfc0/mfc2/cfc2) have one delay slot: the next instruction sees the old register. Counted with
`nsod_mips.py` over the real code ranges: **NINJA.EXE game code: 13,220 loads, 0 cases where the next instruction
reads the loaded register; its libraries: 1,551 loads, 0 cases.** The boot program: 2,411 loads, 6 cases, all a
dummy hardware read followed by `lui` into the same register (a write in the delay slot: the slot's value wins,
which sequential code gives anyway). So the rule for this game can be: **emit loads in order (no delay), and make
the recompiler refuse (report) any instruction in a load delay slot that reads the loaded register**; if a future
game has some, emit those few with a saved old value. No general delay modelling needed here.

### Recompiler (`recompiler/src`)
| File (lines) | What it does | For R3000A |
|---|---|---|
| `ops.def` (387), `decoder.*` (389) | R5900 op table and decoder | MIPS I is a subset: reuse the integer ops, branches, jumps, lwl/lwr/swl/swr as they are. **New**: a PS1 profile that rejects the R5900-only ops (64-bit, MMI, FPU, likely branches, LQ/SQ) so data in text is not decoded as code; COP2 = GTE instead of VU0 macro mode (mfc2/cfc2/mtc2/ctc2, lwc2 0x32 / swc2 0x3A, ~22 commands); COP0 `rfe` instead of `eret`. About 150-250 lines. |
| `elf.*` (290), `program.*` (218) | ELF loading into `Program` | `Program` (image, base, entry, code/data ranges, entries) fits as is. **New**: a PS-X EXE loader (~60 lines; header layout known) and a "relocatable module" loader (WAD member `.bin` at base 0 + its `.rel`). |
| `analysis.*` (1,033) | function discovery (symbols or from the code), jump tables, extra entries, code pointers in data | Reusable: PS1 executables have no symbols, so its from-the-code path is the one used (`docs/specs/discovery.md`). To check on NINJA.EXE: the data in the text section (the census shows ~11k undecodable words in SLUS) must not become functions. For modules: code pointers come from the `.rel` (type-0 words pointing into the module), which is better than guessing. |
| `emitter.*` (1,133) | C++ per function, labels/gotos, delay slots, tail calls, jump tables, externals, checkpoints | The control-flow emission (delay slots, labels, branch-in-delay-slot handling, jump tables, `bozo_call_indirect`, externals/overrides) applies unchanged: MIPS I branches and delay slots are the EE's. **Changes**: (1) memory access helpers (below); (2) GTE ops call a native GTE; (3) **relocated constants** in module code: for a HI16/LO16 pair or a word the `.rel` marks, emit `module_base + k` instead of the literal (base read from the module instance), and J/JAL type-3 targets become direct calls inside the module; (4) the cycle constants (`kBackwardCycles`, `kLeaveCycles`) and the "inner call" model are tuned to TMB's EE reference: a PS1 target needs its own (VSync-paced, see runtime). The register model can stay (32-bit results sign-extended into 64-bit is still correct for MIPS I); a lean 32-bit context would be faster but is not required for a first target. |
| `main.cpp` (255) | command line | New inputs (PS-X EXE, module + rel, `--target r3000`). |

Estimate: **the recompiler is ~75% reusable**; the new work is the decoder profile, the GTE ops, the PS-X EXE and
module loaders, relocation-aware constants, and the memory model. A few days to a week of work for someone who
knows the engine, plus tests.

### Generated-code ABI and runtime core (`runtime/include/bozo`, `runtime/core`, `runtime/ee`)
- `R5900Context` (`context.h`): 128-bit GPRs, FPU, VU0 registers. Usable as is for MIPS I (only `r[]`, hi/lo, pc
  used), but the GTE needs its own state (32 data + 32 control registers): an `R3000Context` or a GTE block added.
  The function signature `void fn(uint8_t *rdram, Ctx *ctx, Runtime *rt)` can stay.
- `ops_mem.h`: the fast path is `addr < 32 MB` (EE games use low addresses). **PS1 code addresses RAM through
  KSEG0 (0x80000000+)**, so every access would take the slow path. New: a PS1 memory model, `addr & 0x1FFFFFFF`
  then 2 MB RAM mirrored, scratchpad 1 KB at 0x1F800000, I/O at 0x1F801000 to the slow path (which this game's
  game code never reaches: section 2). `GuestMemory` (`runtime.h`) is EE-shaped (32 MB, scratchpad at
  0x70000000, VU0 memory) and needs a PS1 layout.
- `FunctionTable` (`runtime.h`): generated table, overrides by address, and **modules** (statically compiled images
  sharing a range, chosen by matching resident identity bytes). That is the right mechanism for the level
  modules; extension needed: a module registered at a base known only at run time (the bump allocator's), and an
  identity check on the unrelocated words (relocation changes ~3,700 words of beach.bin).
- `runtime/ee/kernel.cpp` (1,126), `dispatcher.cpp` (1,206): the EE kernel (threads, semaphores, alarms, interrupt
  handlers, the reference cycle model). **Not reusable as is**: the PS1 BIOS is a different kernel. This game uses
  no threads at all (no OpenThread/ChangeThread in its BIOS stubs): one guest thread plus interrupt callbacks
  (VSync, CD ready/sync, DMA, root counters via HookEntryInt/SysEnqIntRP/events). A PS1 "kernel" is the events
  (Open/Enable/Test/DeliverEvent), interrupt callbacks delivered at checkpoints, and the heap: smaller than the
  EE's. The dispatcher's "run guest until a checkpoint, deliver events" structure is the model to copy.

### Libraries and devices (`runtime/libs`, `render`, `audio`, `app`)
| Part | PS2 piece | PS1 need | Reuse |
|---|---|---|---|
| Window, input, settings, profiler | `app/` (SDL3), `host/` | same | **yes**, as is |
| Present / GL backend | `render/present_gl.cpp` (2,793), `renderer.*` | 2D screen-space triangles/quads/lines/sprites | Partly: `Renderer::draw(Material, matrix, Vertex*)` can draw PS1 primitives (screen space, no depth). **New**: a GP0 packet decoder (walk the ordering table libgpu's DrawOTag sends), a VRAM model (1024x512x16-bit) for LoadImage/MoveImage/StoreImage, texture fetch from VRAM pages with 4/8-bit CLUTs and 15-bit direct, PS1 semi-transparency (4 modes), mask bit, texture windows, draw area/offset; textures re-uploaded when their VRAM changes. This is the largest new piece. |
| Sound | `audio/mixer.cpp` (988) | SPU: 24 voices, 512 KB RAM | **Largely**: the mixer already models SPU2-style voices with the same ADPCM blocks, ADSR, Gaussian interpolation (its comments cite the PS1 SPU's table), reverb, IRQ address. One group of 24 voices, 512 KB, plus CD-DA input (the mixer has an input stream path). The game's libspu calls must be answered natively (new, small). |
| Movies | `libs/mpeg.cpp`, `mpeg_ffmpeg.cpp` | STR v2 + XA in the boot program only | FFmpeg path reusable; FFmpeg has a PS1 STR demuxer and MDEC decoder (to verify in our FFmpeg build). |
| CD | `libs/cd.cpp` (PS2 cdvd, ISO) | libcd: CdControl/CdRead/CdSearchFile, CD-DA play | New (smallish): sectors from the .bin via the same reader as `nsod_disc.py`; CD-DA from tracks 2-44. |
| Pad | `libs/pad.cpp` (PS2 libpad) | BIOS InitPad/StartPad buffers | New, small: fill the BIOS pad buffers each VSync from `app/device_pad`. |
| Memory card | `libs/mc.cpp` | the front end checks the card through BIOS `_card_info` (found in step 4, inside the delfront module); saving not explored | new, small (BIOS card calls and events) |
| GPU/GS, VU0, SIF, IPU, 989snd, libsd | PS2 only | - | not used |
| Tools | `tools/run`, `replay`, `capture`, `symbolmap` | per-frame recording, comparison | the approach carries; `symbolmap` would need a PS1 (PsyQ) signature set. |

### Summary
- **Carries over**: the recompiler's control-flow core, function discovery, function table with overrides and
  modules, the overall runtime structure (guest code runs until a checkpoint, events delivered there), the
  window/input/settings/present stack, the mixer, FFmpeg.
- **New target pieces**: R3000A decoder profile, GTE (ops + exact maths), PS1 memory map, PS-X EXE + relocatable
  module loading, a PS1 kernel (events, IRQ callbacks, VSync pacing), native libgpu boundary + **PS1 GPU renderer
  (VRAM, CLUTs, semi-transparency)**, libcd + CD-DA, libspu front end, pad.
- Design question for the team: a PS1 target inside BozoEngine (a second "machine" beside the EE, sharing
  app/render/audio) or a sibling engine reusing those folders. Not decided here.

## 4. Spike: lifted code running headless (2026-12-07)

Everything here is in this folder: `tools/nsod_lift.py`, `tools/nsod_lift_module.py`, `src/` (runtime, GTE, libcd,
disc reader), `tools/build_spike.sh`, `tests/check_spike.sh`. Nothing from emulator sources; psx-spx only.
Generated code, the dumped executable, the extracted modules and all run output stay in the scratch folder (`NSOD_SCRATCH`).

### How to run it
```
bash tools/build_spike.sh                      # SHA-1 check, dump NINJA.EXE + WAD modules to scratch, lift, build (~5 s)
<scratch>/build/nsod-spike.exe "Ninja - Shadow of Darkness (USA).cue" <scratch>/run 600
bash tests/check_spike.sh                      # 600 frames against tests/spike_baseline_600.txt (hashes only)
```
Output in the run folder: `log.txt` (BIOS calls, first I/O accesses, CD reads, game printf), `frames.txt` (one line
per frame: RAM / scratchpad / GTE hashes, GP0 counts, cumulative GTE ops, the running function; call stack every 30
frames), `gp0_dump.txt` (GP0 packets of the first 8 drawing frames and of the frames in `NSOD_GP0FRAMES`).
Debug switches (environment): `NSOD_PAD="from-to:mask,..."` (scripted pad, masks in rt.cpp), `NSOD_GP0FRAMES=201,451`,
`NSOD_WATCH=lo-hi` (stores that change a RAM range), `NSOD_BREAK=fn` (registers and pointees on entry),
`NSOD_IOTRACE=addr` (writes to one register with the call stack). The first access to unmapped space logs the
registers and call stack and writes a RAM snapshot to the run folder (scratch only).

### What runs (no input, 600 frames; deterministic: two runs give identical frame records)
| Frames | What the game does | Evidence |
|---|---|---|
| 1-5 | crt0, heap, credits printf, interrupts (VSync IRQ through HookEntryInt), SPU init | log |
| 10-19 | ISO directory reads, `LOADPICS\FRONT.PAK`; first draw primitive in frame 19 | CdRead log, GP0 |
| 19-57 | `DELCOMBO\front.JIZ`, `WADS\FRONT.WAD` loaded; the `delfront` module recognised at 0x00128380 and run | log: "frontend init function...!" |
| 151-250 | the 3D front-end scene, 30 fps: ~1,000 polygons per ordering table, ~5,000 GTE ops a frame | frame 201: 880 textured quads (2C), 76 semi-transparent textured (2E), 74 flat (28), E1-E6 |
| 250- | the 2D title/menu: a 320x240 background upload (38,400 words) + 49-98 sprites each frame; card check | frames 251+, log |
| (with pad) | Start: a 3D menu scene with sprite overlay (550-1,070 polys, 41-83 sprites); a selection fades out | `NSOD_PAD`, below |

Throughput: 600 frames in ~7.7 s headless (-O1, all logging on): faster than real time, untuned.

### Size of what was lifted
- NINJA.EXE: 1,080 functions, 75,913 instructions, 8 extra entries (setjmp return points, mid-function targets),
  0 load-delay hazards. 113 of the functions are found only because a level module calls them.
- 19 level modules (every `WADS/*.WAD`): 2,058 functions, ~170,000 instructions, 0 load-delay hazards, all lifted
  at offset 0 with relocation-aware constants (`MB + offset`) and registered by identity words; the runtime sets
  the base where the game calls the module's entry. Only `delfront` has been executed; the other 18 compile and link.

### Lifter rules this game needed (each found by a run stopping, then generalised)
1. A delay slot that is itself a branch target: emitted again after the branch (`goto` past it).
2. Leaf helpers that copy `ra` (`addu t8, ra, zero` ... `jr t8`): a `jr` through any register to the `ra` the
   function was entered with is a return.
3. `jal f` with `addiu ra, ra, K` in its delay slot (3 sites): `f` returns K bytes further on, skipping code.
4. **Non-local returns** (the important one): game code jumps or branches from a callee into its caller's body
   (0x80011ee4 culls an object by `j` into 0x80011c18's epilogue; 0x800146ec branches back into 0x8001406c's loop,
   up to 192 times). Every return now stores its guest target in `Ctx::ret`; after each call the code checks it.
   A different target returns further if an enclosing frame was entered with that `ra`, else jumps there.
   This costs one store per return and one compare per call. It is the general answer to "guest control flow does
   not nest like C++ calls". A PS1 target in BozoEngine needs the same mechanism (or BozoEngine's equivalent).
5. Calls from modules into the executable become lift starts (or extra entries) of the executable.

### Runtime pieces and their deviations from hardware (all knowingly simplified)
- **BIOS**: answered natively, no BIOS image: about 45 A0/B0/C0 calls (strings, heap, events, pad, card, interrupt
  chains, ReturnFromException as a C++ exception back to the interrupt delivery). Fake B0/C0 tables in low RAM
  absorb the pad/card libraries' kernel patches.
- **Memory card**: correction to section 3: the front end *does* check the card (`_card_info`, BIOS A0:AB, from
  delfront). Answered "no card" (SwCARD EvSpTIMOUT). Saving is not explored.
- **Interrupts**: VSync every 20,000 checkpoints (a checkpoint is a backward branch or a call), delivered at the
  next checkpoint. Not cycle-accurate; the frame clock is the checkpoint count.
- **DMA**: completes at once. DMA2 linked lists are walked into a GP0 recorder; DMA6 clears ordering tables.
- **GPU**: no VRAM and no rasteriser. GPUSTAT always reports ready, including "ready to send VRAM" (StoreImage
  polls it; without it libgpu waits for its 4-second timeout); GPUREAD returns 0.
- **CD**: libcd replaced at the function level (CdInit, CdControl/F, CdSync, CdReady, CdRead, CdReadSync): reads
  are instant copies from the `.bin`. CD-DA as of section 4: the play position did not advance and no reports
  were delivered. Superseded by the drive model in section 5.
- **GTE**: our implementation from psx-spx, all commands. Exactness against hardware is **not verified** (no
  reference available in a clean room; the frame hashes only prove determinism, not correctness).
- **SPU**: register file only (SPUSTAT mirrors SPUCNT); no sound.
- **Pad**: the BIOS pad buffers are filled each VSync (digital pad on port 1, scripted with `NSOD_PAD`).

### Where it stopped (resolved in section 5)
- With no input: the title menu, waiting for a button (correct behaviour).
- With scripted Start/Cross presses the menu fades out, then the game waits forever in its CD-audio driver
  (0x800197fc spins in 0x80019904 until the music state machine at 0x80019d20 reaches state 5 or more; it stays
  in state 3, "playing track 37"). The driver polls GetlocP and CdReady; the spike's CD-DA model does not advance
  the play position or report, so the track never ends or reports. Next step for a level load: model CD-DA play
  position and the drive's report/data-ready interrupts (psx-spx "CDROM Controller"), then the level WAD loads
  and its module runs.

### Not verified
GTE exactness; timing (everything is checkpoint-paced); anything visual (no rasteriser: GP0 packets are counted
and dumped, not drawn); audio; the 18 unexecuted level modules; behaviour past the menu.

## 5. Milestone 1: CD-DA drive model, first level (2026-12-07)

The team chose two more milestones on this game before deciding on a PS1 target: (1) CD-DA so a level loads,
(2) a headless rasteriser. This is (1).

### What the game's CD-audio driver expects (read from 0x80019928, state at 0x80019d20)
States: 1 seek to the track (CdControlF SeekP to the track's start from a GetTD table), 2 wait for CdSync complete,
3 GetlocP every frame until the head sits in the track's **pregap (index 0)** for 10 polls, then Play, 4 GetlocP
until **index 1** (the track proper), 0 volume fade in or out, 5 playing: CdReady(1) returns drive **reports**,
and a report whose track number is past the wanted one means the track ended (fade out, replay). The menu exit
(0x800197fc) waits for state 5 or more before stopping the music, so a drive that never moves blocks the game.

### The model (`src/libcd.cpp`, psx-spx "CDROM Controller")
- Commands that take a position (Play, SeekL/SeekP, ReadN/ReadS) move the head there (libcd sends Setloc first).
  Before, SeekP ignored its position and GetlocP reported wherever the last file read had left the head.
- GetlocP: track (owning its 150-sector pregap), index 0 in the pregap / 1 after, position relative to INDEX 01
  (counting down in the pregap), absolute position.
- While playing, the head moves 75 sectors a second (1.25 per NTSC VSync). AutoPause stops at the next track's
  start (CdReady then gives CdlDataEnd). Report mode queues a report every 10 sectors (stat, track, index,
  absolute or relative MSF alternately, peak 0); CdReady(…) returns it as CdlDataReady, else CdlNoIntr.
- Approximations: report cadence and abs/rel alternation are by LBA, not by the MSF sector field; no seek time;
  peak levels are 0 (no audio); CdReady mode 0 is answered like mode 1.

### Result
- No input: the menu as before (the 600-frame baseline changed from frame 160, where the driver now sees a
  moving head).
- Scripted pad (Start, then Start / Cross through the menus): the new-game choice at frame ~790 loads
  `DELCOMBO\forest.JIZ` and `WADS\FOREST.WAD`; the **forest module** is recognised at 0x001695b0 and runs
  ("forest init function...!"), its data loads, level music plays (track 27), and the **level runs**: from frame
  ~946, ~376 polygons + 17 sprites per drawn frame at 30 fps, ~3,550 GTE ops per drawn frame, 1,450 frames idle
  with no stop.
- Input reaches gameplay: holding directions and pressing attack/jump changes the polygon count (250-390 as the
  view moves) and produces bursts of 65-169 sprites (effects); 2,400 frames, no stop. Whether the moves are the
  right ones cannot be judged until frames are drawn (milestone 2).
- `tests/check_spike.sh` now runs two scenarios with baselines: `menu` (600 frames, no input) and `level`
  (1,500 frames, scripted pad into the forest level). Both reproduce exactly.

### Still not verified
The other 17 level modules (only `delfront` and `forest` have run); end-of-track handling over a full track
length; GTE exactness; anything visual; audio.

## 6. Milestone 2: headless rasteriser, first drawn frames (2026-12-07)

`src/gpu.cpp` (~450 lines, written from psx-spx "GPU"): a 1024x512 16-bit VRAM fed with the GP0 packets the
runtime already splits. It covers:
- flat / Gouraud / textured polygons (quads as two triangles), lines and polylines, rectangles and sprites;
- fills, VRAM copies, CPU-to-VRAM loads and VRAM-to-CPU reads (GPUREAD and StoreImage DMA now return pixels);
- 4/8/15-bit texture pages with CLUTs, the texture window, raw versus modulated texels, the four
  semi-transparency modes, the mask bit, the drawing area and offset;
- GP1 display start and mode.

`NSOD_PNG=201,451` writes the display area at those frames' VSync to `frame_NNNN.png` in the run folder, and
`NSOD_VRAMPNG=1` adds all of VRAM. Scratch only, never committed. The frame record gains a VRAM hash.
The rasteriser runs every frame; 600 frames still take about 2-8 s headless.

### What the frames show (judged by eye, frames kept in scratch)
- **Loading picture** (frame 100): the full-screen artwork with its progress bar, correct colours.
- **3D front end** (frame 201): the courtyard (stone walls, water, a fountain) in coherent perspective, with
  the semi-transparent title logo blended over it.
- **Menu** (frame 451): the game's own warning that saves need a formatted memory card (our "no card" answer),
  font sprites with correct palettes.
- **Forest level** (frames 1001, 1201): the ninja in the forest with the full HUD (score, lives, items, health
  bar). After walking right the camera follows past trees and a rock face; depth ordering is right. A later
  frame shows an item counter going from 3 to 4.
- VRAM: two 320x240 display buffers on the left, texture pages and palettes on the right.

### What this settles, and what it doesn't
- **GTE**: geometry from RTPS/RTPT, NCLIP, AVSZ and the lighting ops comes out coherent across the front end and
  a level: no torn, inside-out or misplaced polygons were seen. That is strong evidence the implementation is
  right for this game's use. It is not bit-exactness: small errors (a pixel of jitter, a lighting step) would
  not show at this level of checking.
- **GPU**: the renderer scope matches the estimate. A software rasteriser of this size draws the game
  recognisably. Not done: dithering, rectangle texture flips, exact sub-pixel rules, interlace, GPU timing.
  A production renderer (GPU-accelerated, upscaled, frame-paced) is still the large piece. What is now known is
  the semantics, which match psx-spx.
- Still not verified: audio, the other 17 level modules, gameplay beyond a short scripted walk.

## 7. The port on BozoEngine's PS1 target (2026-12-07)

The spike's runtime and lifter moved into BozoEngine as a second machine beside the EE. They are on BozoEngine's
branch `ps1/target`, merged into its master by pull request TheBozos/BozoEngine#267 (2026-12-08); the engine side
is described in its
`docs/ps1-target.md`. Build this port against a BozoEngine checkout of master (`BOZO_ENGINE`). This
repository is now a BozoEngine port. The spike (`src/`, `tools/build_spike.sh`, `tests/check_spike.sh`) stays as
it was, as the reference the port was checked against.

### Building and running
- `tools/build_port.sh [--window]` does the following:
  - lifts NINJA.EXE and the 19 level modules from the player's disc into scratch, using the engine's lifter
    (bozo-recomp's R3000A profile, built first in scratch; until section 15, `tools/ps1/` in Python) and this game's
    relocation reader (`tools/nsod_lift_modules.py`);
  - builds `port/nsod_main.cpp` against the engine.
- The window build needs BozoEngine's SDL3/ImGui sources (`FETCHCONTENT_SOURCE_DIR_SDL3` /
  `FETCHCONTENT_SOURCE_DIR_IMGUI`, or the network).
- `nsod <cue> [--window] [--hidden] [--soft-picture] [--mute] [--no-intro] [--wav FILE] [--out DIR] [--frames N]`
  (`--no-intro` starts NINJA.EXE directly, without the boot program's movies: section 11):
  - headless, the same per-frame records and `PS1_*` debug switches as the spike (`PS1_PAD`, `PS1_PNG`,
    `PS1_WATCH`, `PS1_BREAK`, `PS1_IOTRACE`, `PS1_POKE`, `PS1_SCENEDUMP`);
  - in the window, the pad comes from the PC's keyboard or gamepad through BozoEngine's bindings.
- `tests/check_port.sh` checks the menu and level scenarios against `tests/port_baseline_*.txt`, and that no GPU
  register is reached. It runs with `--no-intro`, so its frame numbers are NINJA.EXE's own.

### What the port answers natively (`port/natives.txt`, bound in `port/nsod_main.cpp`)
- **libcd** (7 functions) and **StartPAD**, as in the spike.
- **VSync** (0x8005ADA4). A VBlank happens when the game asks for one. The spike instead waited for the game to
  spin out a budget of 20,000 checkpoints. Over the 1,500-frame level scenario, lifted-code checkpoints fell from
  30.0M to 7.1M.
- **libgpu's driver table** (at 0x800684A8; libgpu reads it through the pointer at 0x800684E8). Every libgpu public
  function reaches the GPU through these entries:

  | Address | Entry |
  |---|---|
  | 0x800594CC | queue |
  | 0x800593A8 | GP1 write |
  | 0x800593CC | GP1 read-back |
  | 0x800593E4 | packet |
  | 0x8005942C | ordering table |
  | 0x80058F10 | load image |
  | 0x80059140 | store image |
  | 0x80058CEC | clear |
  | 0x80058C08 | ordering-table clear |
  | 0x80059478 | information |
  | 0x80059A68 | reset |
  | 0x80059BB4 | sync |
  | 0x800597A8 | queue runner |
  | 0x80058BF0 | status |

  The public functions stay lifted with their bookkeeping. The entries were identified from what each does with
  its arguments and the registers it writes.

  ResetGraph's type check answers 0, the original GPU. That is what the spike's register model led the game to
  record.

### Checked
- **Lift.** The engine's lift of NINJA.EXE and the modules is the spike's, line for line (only the generated
  headers' first lines differ).
- **Before the native libgpu/VSync.** The port reproduced the spike's per-frame records exactly (menu and level
  scenarios).
- **After them.**
  - The display pictures at frames 100, 201, 300, 451, 600, 800, 1000, 1200, 1400 and 1500 of the level scenario
    are byte-identical to the spike's.
  - No run reaches a GPU or GPU-DMA register.
  - The records changed (fewer checkpoints, libgpu's queue state in RAM), so the port has its own baselines.
- **Window, hidden, scripted pad.**
  - The game runs at 60.0 frames a second, with steady frame times (16.67 ms average, under 19 ms worst).
  - The window's own captures show the front end, the memory card screens and the forest level with its HUD.
  - The scripted pad moves the ninja.

### Not verified
- A person playing with a keyboard or gamepad (the window was never shown). A play-through of the whole forest
  level.
- Audio: done in section 8.

## 8. Sound: libspu natively, CD-DA (2026-12-07)

Music is CD-DA (tracks 2-44, the game's own CD-audio driver of section 5). Sound effects go through libspu: the game's
sound driver (0x800552E4-0x80056DA8) calls libspu's public functions. libsnd is not linked.

### Which libspu functions reach the sound processor
libspu has no driver table. It writes the processor's registers through a pointer kept in data (0x80069ADC, also
0x80069AA8 for libcd's CD-mix set-up). An I/O profile run (`PS1_IOPROFILE=1`: register accesses counted by function)
over 3,000 frames, through the menus into the forest, showed 12 functions reaching the SPU. A 13th, the DMA end
callback, runs whenever a transfer ends. All 13 are answered natively (`port/natives.txt`). They were identified from
their arguments and the registers they write:

| Address | Role | Native |
|---|---|---|
| 0x8005F100 | `_spu_init` (flag): voices to the silent block at 0x1000, main and CD volume 0 | SpuInitHardware |
| 0x8005F364 | the transfer by I/O (ram, bytes) at the transfer address | SpuWriteByIo |
| 0x8005F59C | the transfer function (2 address, 1 write, 0 read, 3 go) | SpuTransfer |
| 0x8005F4E4 | the DMA channel 4 end callback: transfer callback or event 0xF0000009/0x20 | SpuTransferEnd |
| 0x8005F8AC | one register by index (a value, or an address >> 3) | SpuSetRegister |
| 0x8005F8F8 | one register by index, an address rounded up to 8 (-1, -2: only converted) | SpuSetRegisterAddress |
| 0x8005FF50 | `_SpuSetVoiceAttr` (attr, first, last, noWait) | SpuSetVoiceAttrRange |
| 0x8005CC84 | SpuSetKey (on, voices) | SpuSetKey |
| 0x8005CA4C | SpuGetKeyStatus (voice bit) | SpuGetKeyStatus |
| 0x8005D0DC | SpuGetAllKeysStatus (24 bytes) | SpuGetAllKeysStatus |
| 0x8005D220 | a voice's volume (voice, left, right) | SpuSetVoiceVolume |
| 0x8005CC1C | a voice's pitch (voice, pitch) | SpuSetVoicePitch |
| 0x8005D164 | the main volume (left, right) | SpuSetMasterVolume |

- **Other functions.** The public functions around these stay lifted: SpuInit, SpuSetKeyOnWithAttr (0x8005CC50),
  SpuSetVoiceAttr (0x8005FBB4), SpuWrite, SpuSetTransferStartAddr, the transfer mode and callback setters,
  SpuIsTransferCompleted, SpuInitMalloc and the allocator.
- **Shared variables.** The natives share three libspu variables with the lifted code (`options.libspu`):
  - the transfer address, u16 in 8-byte units, at 0x80069AF4;
  - the transfer callback, at 0x80069B14;
  - the voices' sample notes, u16[24], at 0x80069B74.
- **Key status.** The natives keep the key-on mask themselves. libspu's own mask at 0x80069B44 is read only by
  functions that are now native; SpuInit clears it after `_spu_init`, which clears the natives' mask too.
- **Deferred keys are ignored.** libspu's deferred-key mode is not used by the game. Its flag at 0x80069FA4 never
  changes over a 3,000-frame run (`PS1_WATCH`). The buffer it would fill (0x800DA0A8) is used only by SpuSetKey and
  `_spu_init`, both native: nothing in this build flushes it.
- **CD mix.** libcd's CD-mix set-up (0x8005EA5C: main volume 0x3FFF if zero, CD volume 0x3FFF, the CD input on) is
  reached only from CdReset, inside the native CdInit. The native CdInit does the same. The game calls SpuInit at
  frame 5 and CdInit just after, so the CD input ends on at volume 0x3FFF.
- **The end of a track goes through CdReadyCallback.** The game's music driver installs a ready callback
  (0x80019664). On DataEnd (kind 4) it marks the track ended, and the driver plays it again. Before this, the
  forest's track 27 ended at about frame 12,400 and stayed silent. CdReadyCallback (0x8005C468) is now native: libcd
  keeps the callback and calls it with kind 1 on each play report and kind 4 at AutoPause or the end of the disc. With
  it, Play comes again at frame 12,342. The callback is kept natively, so libcd's own variable in RAM no longer holds
  it; that is the only change in the baselines' RAM digests from frame 150 on.

### Checked
- **No SPU register is reached** in the menu, level and 3,000-frame runs: the I/O profile lists none.
- **Same game logic.** The level scenario's GTE operation count over 1,500 frames is the same as before sound
  (3,156,973). The RAM digests and checkpoint counts change: libspu's busy waits on the processor are gone, and the
  status bytes now come from real envelopes. Frame 1500's picture shows the same forest scene. The baselines were
  refreshed, and each frame's record now carries the digest of its 735 samples.
- **The sound, by numbers.** A 3,000-frame run written to a WAV file (scratch), measured without listening:
  - no clipped samples;
  - the title track and the forest's track 27 at the levels of the tracks themselves, halved by the 0x3FFF CD volume
    (track 27 alone has an RMS of about 4,000; the level's mix has an RMS of about 2,000, with effects on top);
  - the effects tonal, not noise: the energy of their sample-to-sample differences is 0.001 to 0.04 of their energy,
    against about 2 for white noise.
- **CD-DA needed the disc reader to read every track file of the .cue.** It used to read track 1's file only, and
  returned nothing past it.
- **Long runs.** Two 24,000-frame soaks (about 6 min 40 s of game time; random input, seeds 0 and 1): no fatal
  error. Seed 0's WAV has no clipped samples. Its music stopped at about 210 s, before the end-of-track fix above;
  the fix was checked on the frame of the second Play, not by a second soak.
- **Heard.** The user listened to a 233 s WAV of the forest level (through the track's end and its second Play)
  and judged it right: music, effects and the restart (2026-12-07).
- **`tests/check_port.sh` stopped after the first scenario that differed** (`diff | head` under `pipefail`). Fixed.

### Not verified
- Compared with a console. The CD volume (0x3FFF, about half scale) against the effects' level
  is as libcd sets it, not measured.
- Timing within a frame: a key on takes effect at the next VBlank's samples (up to 16.7 ms later than on the console).
- Reverb (the game sets only its work area address), noise and pitch modulation: not used here, not played.

## 9. The picture at the window's resolution (2026-12-07)

The window now draws the game's picture with the engine renderer, at the window's size times the render scale,
instead of scaling the soft rasteriser's 320 x 240 picture up. This is the engine's GL picture (BozoEngine
`docs/ps1-target.md` section 4): the soft rasteriser still draws everything into picture memory and stays the
authority for what the game reads back, its textures and the per-frame records; a recorder keeps each primitive
drawn into the displayed buffer as a renderer draw, with its texture page decoded from picture memory.

- `nsod <cue> --window` draws the GL picture; `--soft-picture` shows the soft picture as before.
- Headless runs are unchanged: the recorder is off, and both baselines match without a refresh.

### Checked
- **Same game.** Two hidden, muted window runs of 1,310 VBlanks with the level's pad script, one per picture: their
  per-frame records (RAM, scratchpad, GTE, picture memory) are identical.
- **Same picture, sharper.** Captures at VBlanks 150, 300, 450, 600, 1000 and 1300 (1280 x 960, the menus, the
  memory card notice, the forest level), box-filtered to 320 x 240 and compared with the soft picture's: mean
  difference 2.1 to 7.3 levels of 255, 0.8 to 7.3 % of pixels off by more than 24. Judged by eye, the differences
  are edges, the soft picture's blur from scaling it up, and minified textures (the tree leaves), which the soft
  rasteriser samples sparsely at 1x. Semi-transparency (the notice's darkened scene), the HUD and the text match.
- **Coverage.** 1,265 of the 1,310 VBlanks drawn by the renderer; the other 45 are the boot, before any primitive.
  130 times a non-primitive write folded a buffer's draws into its backdrop (that frame shown at 1x where written).
  1,020 page decodes over the run.

### Not verified
- Played by a person in the GL picture; frame rate with it (the runs were paced, not timed).
- What causes the 130 folds (which uploads or copies, in which scenes).
- Scenes past the forest level's start by eye (section 10 replays every level by script), movies (24-bit: the
  soft picture), and render scales other than the default.
- Not reproduced: the mask bit, dithering, sub-pixel vertex positions.

## 10. Every level, the movies, the bosses (2026-12-07)

### Starting any level
NINJA.EXE keeps a table of 19 levels at 0x80060944 (72-byte entries, the name pointer first): 0 forest,
1 cemetary, 2 monesext, 3 monesint, 4 hell1, 5 catacomb, 6 cloud1, 7 cloud2, 8 beach, 9 hell2, 10 mountain,
11 mount2, 12 icywild, 13 tunnel, 14 cave, 15 hell3, 16 endseq, 17 shop, 18 front. The main loop (0x8001A4E0)
keeps the current level at 0x8006BA44 and loads it through 0x8001D6D0 / 0x8001D75C (its WAD and module). When a
level ends, the next one is: after the front end, the start level (0x8006BA30); after the shop, the level after
the one that led to it; after levels 0, 1, 2, 4, 5, 6, 7, 8, 11 and 12, the shop; otherwise the next level.

The front end's module (delfront, loaded at 0x00128380) has its own start level at 0x801345BC: New Game clears it,
and at frame 787 it is copied to 0x8006BA30. BozoEngine's `PS1_POKE="780:801345bc=N"` (a RAM word written at a
VBlank, debugging only) writes it in between, so a new game starts at level N. `tests/level_sweep.sh` does this
for every level, headless, with the menu pad script of `tests/check_port.sh`.

### Checked
- **All 18 levels run.** 3,000 frames each, headless: each loads its module and runs to the end, exit code 0, no
  fatal error, no GPU register reached. The only I/O accesses are the boot's (frames 5 and 6), the same in every
  run; the only libspu note is the reverb area's. The tunnel moves on to the cave by itself.
- **Bosses reached**: PNGs at frames 1,100, 1,600 and 3,000 show the hell1 dragon, the hell2 monster and the hell3
  arena, the shop, and the end sequence's credits. Not fought: the pad script only gets through the menus.
- **The GL picture on every level.** A dump of each level's draws (`PS1_SCENEDUMP`) replayed at 1x by a scratch
  script with GL's rules, against the soft picture of the same frame: 0 to 2.5 % of pixels off by more than 24 at
  frames 1,600 and 3,000 (most under 1 %). Two recorder bugs found and fixed in BozoEngine on the way: a 583-pixel
  additive quad the hardware skips (512 high or more) was drawn over hell2 (32 % off before); and GL samples a
  pixel at its centre where the hardware samples its integer point, which shifted texels by half a pixel (cemetary
  17.5 % off before, 1.7 % after). The rest: slanted edges, and the soft rasteriser's 5-bit blending.
- Headless baselines unchanged (the recorder is off there).

### The movies
The disc's `FMV/LOGO.FMV` and `FMV/USA.FMV` (STR video with XA audio) belong to the boot program, `SLUS_004.35`.
It starts NINJA.EXE through the BIOS LoadExec (A0:51, its stub at 0x80013234, one caller, 0x80010F7C). When this
section was written the port started NINJA.EXE directly and skipped both movies; section 11 adds the boot program.
(The "language menu" read from its strings in section 2 turned out to be dead code: section 11.)

### Not verified
- Levels played through, bosses fought, a level's end reached by play (the transitions above are read from the
  code, and seen only for the tunnel).
- The GL picture in a window past the forest level, by eye; the replay is a script, not the renderer.
- Whether the end sequence leads back to the front end.

## 11. The boot program: movies, then NINJA.EXE (2026-12-07)

The port now starts where the console does: with `SLUS_004.35`, which plays `LOGO.FMV` and `USA.FMV` and then
starts NINJA.EXE through LoadExec. `--no-intro` keeps the old start (NINJA.EXE directly).

### What the boot program does (main at 0x80010E9C)
- Init (0x800114A8): ResetCallback, SpuInit, CdInit, PadInit, StartPAD, ResetGraph, the display.
- The movie player (0x800118F4) plays `\FMV\LOGO.FMV;1` (817 frames), then `\FMV\USA.FMV;1` (2,479 frames) unless
  the first returned 2. Per movie: StSetRing (32 slots), StSetStream, CdControl(Setloc), CdRead2(0x1C0: double
  speed, streaming, XA on); per frame StGetNext, DecDCTvlc (lifted), StFreeRing, DecDCTin (24-bit), DecDCTout by
  16-pixel slices, each slice put on screen by LoadImage in the out callback (0x80011C80). Before and after a movie
  it sets the CD's sound with CdMix; the last call, just before LoadExec, sets every attenuation to 0.
- Then StopPAD, SpuQuit, StopCallback, `_96_init` (A0:71), and LoadExec("cdrom:\NINJA.EXE;1", 0x801FFFFC, 0).
- **The language menu is dead code** in this (USA) build: the function at 0x80010F98 holding "Select your language"
  and its strings has no caller. There is no menu to show.
- Its libraries are older than NINJA.EXE's (1997 `$Id` strings), so NINJA.EXE's addresses do not carry over: each
  function was identified by its calls, strings and the registers it reaches. `port/natives_boot.txt` lists them.

### What answers it natively (all in BozoEngine, `docs/ps1-target.md`)
- The same kinds of natives as NINJA.EXE: VSync, StartPAD/StopPAD, libcd (plus CdControlB, CdMix,
  CdSearchFile), and libgpu's driver table (at 0x80020ED4, the same order as NINJA.EXE's).
- **libcd's streaming** (StSetRing, StSetStream, CdRead2, StGetNext, StFreeRing, StUnSetRing): the drive reads the
  file at 150 sectors a second at double speed and puts each video sector in the library's ring, as the library lays
  it out (headers, then data).
- **XA-ADPCM**: the movie's audio sectors (file 1, channel 1, stereo 37.8 kHz 4-bit) are decoded per psx-spx and go
  into the CD input at 44.1 kHz.
- **libpress's driver** (MDEC_reset, MDEC_in, MDEC_out, their syncs, status): MDEC decoding per psx-spx; the
  default quantisation and scale commands of MDEC_reset(0) are read from the boot program (0x800214F8,
  0x8002157C).
- **LoadExec** switches programs: the kernel's state and libcd are reset, and NINJA.EXE is bound, loaded and started
  with the stack LoadExec gives. The boot program is lifted with `--prefix boot --namespace boot` so its functions do
  not collide with NINJA.EXE's.
- CdInit puts the CD's attenuations back to normal, as libcd's does. NINJA.EXE never calls CdMix, so without this
  the boot program's final CdMix(0) muted all of the game's CD music.

### Checked
- Headless, 14,500 frames, exit code 0, no GPU register reached: LOGO.FMV streams from VBlank 8, USA.FMV from
  1,648, LoadExec at 11,583, NINJA.EXE loads its front end module (delfront) and reaches the memory card screen.
  USA.FMV takes 9,930 VBlanks, its 24,818 sectors at 150 a second.
- Picture: PNGs of LOGO.FMV (the publisher's logo), USA.FMV (320x176, the opening scene), NINJA.EXE's loading
  screen and its front end are right, by eye.
- Sound: a WAV of the run has sound through both movies (RMS 900 to 4,300 per 10 s), silence while NINJA.EXE loads,
  then the front end's CD music, as when NINJA.EXE starts alone.
- A hidden, muted window run (OpenGL), 14,500 frames: the same picture at 1280x960, real time (242 s), exit code 0.
- `tests/check_port.sh` (with `--no-intro`): both baselines unchanged. The engine's tests pass, with a new movie test
  (`ps1_movie`: MDEC macroblocks of known pixels, an XA sector of known samples, CdMix and CdInit).
- Re-lifting NINJA.EXE without `--namespace` gives byte-identical sources.
- No frame dropped: each stream's end is logged with what it delivered. LOGO.FMV: 817 frames into the ring, 0
  dropped, 510 audio sectors (the player stops at its 817th frame, before the file's last audio sectors). USA.FMV:
  2,479 frames, 0 dropped, all 3,090 audio sectors.
- Skipping, headless with `PS1_PAD`: Start held during LOGO.FMV (frames 400 to 410) ends it at frame 196 and skips
  USA.FMV too (the player returns 2); Cross during USA.FMV (frames 2,500 to 2,510) ends it at frame 213. Both go on
  to LoadExec and the front end module, with the same GTE operation count as the unskipped run.

### Not verified
- Watched or heard by a person in a window; the checks above are PNGs, a WAV's levels and logs.
- Sound and picture in sync, beyond both movies taking their real length. Both come from the same sectors at the
  drive's pace; the sound waits for 3,000 samples (79 ms) before it starts, which the picture does not.

## 12. Widescreen, the video settings, cheats and Exit to desktop (2026-12-07)

The options of BozoEngine's PS2 ports, in the settings window (F2), in the game's own pause menu and in the front
end's OPTIONS menu.

### Widescreen (BozoEngine `docs/ps1-target.md`, "Widescreen")
- NINJA.EXE uses one reversed ordering table of 2,560 entries a frame. It is cleared with ClearOTagR; OT[0] is at
  0x80093B14, and the draw list starts with a DR_ENV node. The whole 2D is linked from the second-to-last empty entry
  the walk meets (OT[1]): the HUD, the pause menu, the front end's text and the logo. So `setUiSlots(2)`.
- The front end's rain is lines in that same entry: the engine keeps lines 3D.
- The game's culling is against its 4:3 screen after the projection. The engine narrows RTPS/RTPT's X, so it culls
  against 16:9.

### Cheats (the player's counters, found by RAM dumps and checked by writing them)
- gp is 0x8006A2B0. The code at 0x800479AC sets four counters to 3 at a level's start.
- Lives: 0x8006D030. The HUD's first icon shows at most 9.
- Potions: 0x8006D0A0 (the second icon).
- Smoke bombs: 0x8006D07C (the third icon).
- Health: 0x8006D09C, 16.16 fixed point. Writing 0x200000 shows the bar at 40%, so 80.0 is full.
- 0x8006D05C also holds 0x500000 but is not what the bar shows; the port takes it as the most health.
- `port/nsod_menu.cpp` applies the cheats at each VBlank, only while NINJA.EXE runs (its string "RETU" at
  0x8006A53C):
  - infinite health: health is raised to 0x8006D05C;
  - infinite lives: lives are held at 9;
  - infinite items: potions and smoke bombs are held at 9.

### The pause menu (Start in a level)
- 0x8001B4C8 is a loop of its own. Each turn it reads the pad (gp+13112 held, gp+13124 before) and calls
  0x8001BA60(last row) for the cursor (gp+5984) and the two volumes (gp+6052 effects, gp+6088 music, each 0 to 2).
- It draws with 0x8001BE60, or 0x8001BC40 for the quit question (gp+5988 = 1).
- The rows come from a table at 0x8006A878: a y and a string table by language each. They go through the text
  function 0x800180A0(string, x, y, colour, flags).
- The PAUSED title goes through 0x80051A9C, and the box through 0x8001C21C and the rectangle function 0x80051A28.
- Colours: rows 0x804050; the selected row pulses through the table at 0x8006079C.
- Cross acts on its release: row 0 returns to the game, row 3 asks before quitting to the title; other rows do
  nothing. Start leaves the pause.
- The port answers 0x8001BA60, 0x8001BE60 and 0x8001C21C (`port/natives.txt`) with the same rows, then VIDEO,
  CHEATS and EXIT TO DESKTOP, in the game's font and colours.
- The box is drawn seven rows tall always: the paused picture under it is not redrawn, so a shorter box would leave
  a longer list's rows showing.
- VIDEO shows the window's settings: widescreen, resolution, anti-aliasing, textures, display. The frame rate stays
  60: a PS1 picture has nothing to draw between two of the game's frames.
- CHEATS shows the three cheats.
- EXIT TO DESKTOP asks as the game's own quit question does (YES, NO; NO first), then ends the run.
- On a page, Up/Down move, Left/Right or Cross change a value, and Triangle, Circle or BACK return. The game reads
  neither Start nor Cross while a page is open.
- The settings window (F2) has the Video tab (the engine's), a Cheats tab and a Game tab (Exit to desktop, with a
  question first).

### The front end's OPTIONS menu
- It is the function at offset 0x3FF8 of the front end's module (delfront), called directly each frame by the
  module's main function (offset 0xE80). One function does the whole menu.
- Its state is at module + 0xBA34: 0 closed, 1 sliding in, 2 open, 3 sliding out, 4 gone. The panel's x is at
  + 0xC248 and its speed at + 0xC258, both 16.16.
  - Sliding in: the speed is raised by 0x18000 a frame, but never above -0x40000. At x < 0 the menu is open.
  - Sliding out: the speed falls by 0x18000 a frame. Past -320, the menu goes on to one of three places:
    - the title menu, when Triangle started the slide (+ 0xBA24);
    - SCREEN ADJUST, for row 2;
    - CONTROLS, for row 3 (it calls module + 0x5F68).
- It draws, offset by the panel's x:
  - the title's panel through module + 0x1B70(x, y, w, h), and OPTIONS (module + 0xAA5C, by language) through
    0x80051A9C;
  - the box, at y 0x7C, 0x68 tall;
  - four rows at y 0x80, 0x90, 0xA0, 0xB0: the two volumes (formats 0x80060724 and 0x80060738), then SCREEN ADJUST
    and CONTROLS (module + 0xAC8C, + 0xACA0);
  - the hints at y 0xD0: buttons through 0x80051C70, and SELECT, BACK and MOVE. Each language has its own x, and
    three languages use the small font (0x800180A0).
- Colours: rows 0x606060, the selected row the pause's pulse, the title 0x323280.
- The pad (module + 0xB0D4, held) is read only when the menu is open and in place:
  - Cross or Start sets + 0xB660, and the row acts on its release:
    - the effects' volume: the next one, its level set, the effect playing stopped (0x80056894);
    - the music's volume: 0x80019CE0 with the level from 0x80067878, then 0x80019574;
    - rows 2 and 3 slide out.
  - Triangle slides out to the title menu.
  - Up and Down move once per press (+ 0xB080). The row is at + 0xB674.
  - Sounds: 0x40 to move, 0x41 to act, 0x3F to go back.
- The port routes offset 0x3FF8 through the dispatcher (`port/natives_modules.txt`, `tools/nsod_lift_modules.py`;
  BozoEngine's `bindModule`). `frontOptions` in `port/nsod_menu.cpp` does the same steps, with these changes:
  - VIDEO, CHEATS and EXIT TO DESKTOP come after CONTROLS;
  - the box is grown upwards to hold seven rows (y 0x4C, 0x98 tall; rows from y 0x50), so it ends where the game's
    does, above the hints;
  - those three rows open the pause menu's pages in the same box. A page belongs to the menu that opened it.
  - Triangle, Circle or Cross closing a page does not act again in the rows: the rows wait for the button's release.

### Checked
- Culling, hidden muted window runs: levels 1, 3, 8 and 12 at frame 1650, 16:9 against 4:3 (PNGs). No geometry is
  missing at the widened sides.
- Earlier: the forest level, its pause and the title were right at 16:9.
- Pause menu, headless with `PS1_PAD` (PNGs):
  - the seven rows;
  - each page;
  - a cheat turned on;
  - BACK, Triangle and Circle;
  - the game's own quit question in the taller box;
  - EXIT TO DESKTOP, YES: the run stops with code 0 at the next VBlank.
- Cheats: with the three on, health, lives and both items were written low at frame 1900. Thirty frames later the
  HUD shows 9, 9 and 9 and a full bar.
- The pause menu at 16:9 in a hidden window: centred, the HUD at the edges.
- `tests/check_port.sh`: both baselines unchanged. The engine's 79 tests pass.
- The front end's OPTIONS menu, headless with `PS1_PAD` (PNGs):
  - the seven rows and the hints;
  - the VIDEO page, with widescreen turned on then off;
  - the CHEATS page, with a cheat turned on;
  - Triangle and Circle closing a page, which leaves the OPTIONS rows open;
  - EXIT TO DESKTOP: NO returns to the rows, and YES stops the run with code 0;
  - the game's own rows unchanged: the effects' volume changes, and SCREEN ADJUST and CONTROLS open and come back
    to OPTIONS.
- After the front end's menu: `tests/check_port.sh` unchanged, and the engine's tests pass (80, with the module
  test).

### Not verified
- The front end's OPTIONS menu at 16:9 and in a visible window.
- Languages: the game's own rows follow the game's language, but VIDEO, CHEATS, EXIT TO DESKTOP and the pages' rows
  are in English in every language (in the pause menu too).
- Seen by a person in a visible window: the Cheats and Game tabs, the VIDEO page changing the window's settings
  through video.ini, and the pause menu at other resolutions.
- Cheats over a whole level played by a person: a death with infinite lives, health raised during a boss.
- Whether 9 is the most the game itself gives of each item.

## 13. Memory card saves (2026-12-07)

The game saves in the shop (SAVE GAME) and loads from the title menu (LOAD GAME). It also reads its save at boot,
for its settings and high scores. BozoEngine answers the card (runtime/ps1/memcard.cpp) over a card image.

### How the game uses the card
- No card code in NINJA.EXE. The front end's module (delfront) and the shop's each link their own copy of the card
  library, with stubs to the BIOS:
  - `open`, `read`, `write`, `close`, `format`, `firstfile`, `nextfile` (B0:32, 34, 35, 36, 41, 42, 43);
  - `_card_info`, `_card_load` (A0:AB, AC);
  - `_card_write`, `_new_card` (B0:4E, 50).
- Events: it opens eight events, the SwCARD (F4000001h) and HwCARD (F0000011h) classes, each with EvSpIOE, EvSpERROR,
  EvSpTIMOUT and EvSpNEW, in mode 2000h. A wait tests the four events of one class, for up to 200 VBlanks.
  - The card's state: `_card_info`, then a wait on SwCARD. EvSpNEW clears the card (`_new_card`, then
    `_card_write(port, 63, 0)` and a wait on HwCARD). Then `_card_load` and a wait on SwCARD. EvSpTIMOUT means no
    card.
- The file: `bu00:BASLUS-00435-NINJA` and two spaces, one block. Everything is synchronous:
  - Reading: `open(name, 1)`, `read` of the 512-byte header ("SC", then 11h and 1 at bytes 2-3: one icon frame, one
    block), then `read` of the 2,048 bytes of data.
  - Writing: `open(name, 2)`. When the file is not there, `open(name, 10200h)` creates it with one block. Then
    `write` the header and `write` the data.
  - Free space: `firstfile("bu00:*")` / `nextfile`, 15 blocks less the files' (size + 8191) / 8192. The card is
    full at 0.
- The save holds the high scores, the cash, the smoke bombs, the smart bombs, the power, the level and the weapon.
  Loading continues at the level after the shop it was saved in.

### The port
- `--memcard FILE` puts a card image in slot 1, and `--no-memcard` leaves the slot empty. A shown window defaults to
  memcard1.mcd in the working folder (where video.ini goes). A headless or hidden run has no card unless it asks, so
  `tests/check_port.sh` is unchanged.
- With a card the front end skips its warning screen. A pad script written for the no-card menus lands elsewhere:
  with a card, Start on PRESS START opens the menu, and Start again picks START GAME.

### Checked (headless, `PS1_PAD`, PNGs, on a card image in scratch)
- At boot, with an empty card: CHECKING THE MEMORY CARD, then PRESS START (no warning).
- In the shop (started with `PS1_POKE` of the start level, 11h, each frame from 650 to 770):
  - SAVE GAME, "would you like to create a savegame file", YES: the file is created and both writes complete;
  - GAME SAVED OK, and the image is a 128 KiB card with the file.
- In the title menu, LOAD GAME, YES: the save is read ("Restored data from savegame struct ok"), and the game
  continues at the cemetery (level 1, the one after the shop that followed the forest).
- A second save over the first: the overwrite question, then GAME SAVED OK.
- In the dialogs, YES or NO is selected when it is white; the purple one is not.
- `tests/check_port.sh`: both baselines unchanged. The engine's tests pass (81, with the memory card test).

### Not verified
- In a visible window, played by a person.
- A card from an emulator, a full card, a card taken out during a save, the card in slot 2.
- The "new card" path (EvSpNEW, then the card cleared), which BozoEngine never answers.

## 14. Save states (2026-12-07)

BozoEngine's PS1 runtime saves the whole game state at the end of a VSync call (docs/ps1-target.md section 3,
"Save states"). The port adds:
- In a shown window: F6 picks the slot, F5 saves it, F7 loads it, and F2 has a Save states tab. The files are in the
  user folder's `states/`.
- `--save-at N FILE` saves a state at the first VSync from VBlank N on. `--load-state FILE` starts the run from a
  state. Both are for tests; FILE goes in scratch.
- Its own section, `nsod.menu`: which of the port's pages is open, its row, and the buttons it last saw. The cheats are
  the player's settings, not the game's state, so a load keeps them as they are.
- A state is tagged `SLUS-00435`: a state of another game is refused. The memory card is not part of a state.

### Checked (headless)
A state was saved, then loaded in a new process, and the per-frame records after it were compared with the run that
saved it (RAM, scratchpad, GTE, picture memory, sound hashes, checkpoints, the running function):

| Where | Saved at VBlank | Calls deep | VBlanks compared | Different |
|---|---|---|---|---|
| The forest level (`tests/check_port.sh`'s pad script) | 1201 | 4 | 299 | 0 |
| The front end (delfront, a code module) | 500 | 7 | 200 | 0 |
| The boot program's first movie (MDEC, stream, XA) | 301 | 3 | 1199 | 0 |

`tests/check_port.sh`: both baselines unchanged.

### Not verified
- F5, F7 and the Save states tab in a visible window.
- A state saved in one program and loaded after the boot program's LoadExec into the other. The runtime finds the
  program by its file on the disc, but this was not tried.

## 15. The lift through bozo-recomp (2026-12-08)

`tools/build_port.sh` now lifts with bozo-recomp's R3000A profile instead of the engine's Python lifter. It builds
bozo-recomp alone from the engine (`<scratch>/port/recomp`, no tools, no tests), then:
- NINJA.EXE: `bozo-recomp --profile r3000a ... --prefix game --files 8`, with the same externals, calls and pointers;
- the boot program: `--profile r3000a ... --prefix boot --namespace boot --files 2`;
- each level module: `tools/nsod_lift_modules.py` writes its relocations (`<level>.relocs`) and natives
  (`<level>.ext`) next to the output and runs `--profile r3000a-module`.

The profile's output is the Python lifter's, line for line but the first comment (the engine's
`ps1_r3000a_profile` test, and a comparison of this game's 71 lifted files). The rebuilt port's lift is the same as
the last Python lift but that comment, and both baselines match.

## 16. The window's icon and the engine pin (2026-12-08)

- `nsod.exe` carries an icon, a UTF-8 manifest and its version information on Windows (`port/app/nsod.rc`). The icon,
  `port/app/nsod.ico`, is written by `docs/branding/make_logo.py` with the README's PNGs: The Bozos' clown as a masked
  ninja, generic shapes only.
- BozoEngine is to come from its releases, as for the other ports: `cmake/bozo_engine.json` pins one by version and
  SHA-256, and `cmake/bozo_engine_fetch.cmake` (Shinobido_WOTN_Recomp's) fetches it into `BozoEngine/`. The build
  uses it when `BOZO_ENGINE` (`tools/build_port.sh`) or `BOZO_ENGINE_DIR` (CMake) names no other tree.
- The pin is BozoEngine 0.7.39 (TheBozos/BozoEngine#268, tag v0.7.39), the first release with the PS1 target; 0.7.38
  predates TheBozos/BozoEngine#267. Until it, the pin was empty and the fetch stopped with a message asking for a
  checkout; that message stays for an empty pin.

### Checked
- The window build's `nsod.exe`: Windows reads its description, product name and version 0.1.0.0, and its icon.
- The headless build: `tests/check_port.sh`, both baselines unchanged.
- The empty pin: `cmake -P cmake/bozo_engine_fetch.cmake` stops with the message.
- The 0.7.39 pin, without `BOZO_ENGINE`: `tools/build_port.sh` fetched the release (SHA-256 checked, `.release`
  written), built bozo-recomp and the port from it, and `tests/check_port.sh` matched both baselines. A second fetch
  downloads nothing.

### Not verified
- The window build on the fetched release (its SDL3 and Dear ImGui sources come from the network or
  `FETCHCONTENT_SOURCE_DIR_*`, as before).

## 17. The first play session, and the money cheat (2026-12-08)

### Played
The user played the window build made from BozoEngine 0.7.39 (`tools/build_port.sh --window` without `BOZO_ENGINE`), with
a PS4 controller and sound, for 872 s (52,313 frames). Judged: "works quite fine". From its log:
- The boot program's movies, LoadExec, the front end, the forest level played to its end (frames 7,263 to 49,494), the
  shop, then the cemetery's start; the run ended with code 0, no fatal error, no GPU register reached.
- 59.99 game frames a second over the whole run.
- The F2 Video tab was used: render scale 1.5 and 2, fullscreen, then borderless at 1920x1080, 8x anti-aliasing,
  widescreen on (video.ini). F5 saved a state in the forest (frame 47,737); F7 was not used. No memory card save.
- Not sure every sound cue was heard: not compared with a console.

Seen in the log, not reported by the user:
- **Uneven pictures.** In long stretches (the front end, frames 4,459 to 6,385, windowed; the forest, frames 7,588 to
  14,085, 28,629 to 34,525 and 42,216 to 48,717) up to half of each 2 s slice's pictures came 21 to 30 ms after the
  one before, while the game ran 60 frames a second and the average stayed 16.67 ms. Between them, 0 to 5 over 20 ms.
  Traced below ("The uneven pictures"): not what the screen showed.
- **The controller dropped once** (frame about 25,100: "no gamepad", then found again): two pictures 654 and 468 ms
  late around it.
- Two pictures about 650 ms late at the switches to fullscreen and borderless (expected for a mode change).

### The uneven pictures
- What the line measures: with the frame rate "game" (BozoEngine's `runtime/app/window.cpp`), the present loop waits
  for the game's next picture (`waitForFrame`), takes the time, then draws, swaps and waits for the swap (glFinish, at
  the refresh). The game's frames end on the refreshes (`FramePacer`, display lock: "display 16.667 ms" all through the
  log). So a picture's time is its refresh plus that frame's work on the game thread, and the time between two pictures
  is 16.67 ms plus the difference of two frames' work. It says when the game finished a picture, not when it was shown.
- The game thread's work varies from frame to frame. Hidden window, from the play session's state (the forest, the
  frames after 47,737, inside one of the stretches), `PS2X_FRAME_STATS=1`, 1,160 frames:
  - with another port compiling and a game running on the PC (CPU 88 % busy, 0.4 GB of 32 free): work 5.4 to 6.3 ms
    a frame on average, 9 to 12.5 ms p95, 15.7 ms max after the first slice;
  - after that build ended (PC 23 to 47 % busy, 11.5 GB free): 4.3 to 5.0 ms on average, 7.75 to 10.25 ms p95, 13.7 ms
    max; none over 16.7 ms but two in the first slice (the state's load).
  A frame of 3 ms after one of 11 makes a picture 8 ms "late" by the line's count, while both are ready well before
  their refresh.
- What the screen showed: in 167 of the 173 slices of 2 s with more than 5 "over 20 ms", the window presented 60 times
  a second and 120 new pictures: a new picture at every refresh. The other 6: the switches to fullscreen and to
  borderless (frames 6,023 to 6,385), and two slices where the game itself made 58 frames a second (frames about 34,500,
  and 49,674 just after the shop's load). Outside those, 6 slices were short: the boot (frame 120), the controller's
  drop (25,141 and 25,262) and three of 115 to 119 pictures.
- So most of those "late" pictures were not late on screen. Measuring at the present was then added to BozoEngine
  (TheBozos/BozoEngine#271: the line gives both, "as finished" and "as shown"), and it found a real hitch hidden in
  the count. Shown, muted window at 1280x720, the forest from the play session's state, 40 s each:
  - default settings: 0 to 1 pictures over 20 ms per 2 s, both ways;
  - the play session's settings (8x anti-aliasing, 16x texture smoothing, widescreen): 53 to 61 of 120 over 20 ms as
    finished, but 0 to 4 as shown, max 32 to 36 ms: a picture held for two refreshes.
  So with those settings a few pictures every 2 s were doubled; the play session probably had them too.
- Traced setting by setting (same window and state, 10 slices of 2 s from frame 48,300 each; pictures over 20 ms
  as finished / as shown, and the longest as shown): nothing 118 / 0, 19.9 ms; 8x anti-aliasing 3 / 3, 21.1 ms;
  16x texture smoothing 460 / 7, 21.4 ms; widescreen 0 / 0, 18.8 ms; all three 405 / 1, 20.8 ms. No picture held
  for two refreshes this time, with any setting: the 32 to 36 ms of the earlier runs did not come back, so they were
  not the settings' doing (something else on the PC then, most likely).
- Texture smoothing costs nothing here: the engine applies it only to draws that are not nearest-sampled, and every
  PS1 draw is (the textures sampled as the console does). A capture with 16x smoothing and one without, same state
  and second, are the same to the pixel. The 460 "as finished" of that run was the PC: repeated, without smoothing
  1 then 338, with it 1 then 282 (and a picture held 212 ms in one run without it), while another session's file
  search kept a core busy. The "as finished" count follows the PC's load; read it beside "as shown" only.
- Smoothing then made to do something (TheBozos/BozoEngine#275, released in 0.7.43): textured polygons keep
  point sampling where their texture is drawn as large as its texels or larger, and get trilinear, anisotropic
  levels where it is smaller; the levels averaged by alpha (cutouts keep their size and colour), tested at half.
  Sprites and the HUD (rectangles) are untouched. In the forest at 1280x720 it changes the distant stone wall, the
  boss's face (its striped fur stops making moire) and the steep faces' edges, 4% of the picture; the HUD is the
  same to the pixel. Timing, alternated without and with it: no picture over 20 ms either way past the load.

### Lines along the HUD's sprites

- Seen while those windows ran: thin lines along the HUD's sprites (left of the item counts, along the top of the
  health bar, a short one left of the right-hand gauge in widescreen), with every setting, 8x or not.
- The sprites are rectangles with exact texture coordinates (a count's digit u 200 to 207). At 3x a pixel centre
  falls right on the sprite's left edge, where u is exactly 200; rounding covered it with u just under, and the
  nearest texel was 199, the end of the font's previous glyph. Same in v above the bar (row 15 of its page).
- Fixed in BozoEngine (TheBozos/BozoEngine#273, released in 0.7.42): the PS1 draws 1/128 pixel up and left,
  off the centres of usual scales, the same pixels and texels at 1x (a bias on the texture coordinates instead only
  moved the line to the bottom edge); and with anti-aliasing the texture coordinate interpolated at the covered
  samples' centroid, since a pixel drawn for an edge sample otherwise takes its coordinate from its centre, outside
  the sprite (the lines came back along the bottom with 8x). Checked on window captures at 1280x720: default,
  widescreen, 8x, and all three: no line left; engine ctest 88/88.

### Infinite money
- The coins (the HUD's top right, three digits; the shop's count) are a word at 0x8006D044, beside the other counters
  of section 12. Found in a RAM dump of the play session's state (325 coins, the only 32-bit word holding 325) and
  checked by writing it: 999 in the forest, the HUD shows 999 and the game keeps it; 456 in the shop (started with
  `PS1_POKE` of the start level), the shop shows 456.
- The cheat holds it at 999 at each VBlank while NINJA.EXE runs, like the others: a row in the pause and front end
  menus' CHEATS page and in the F2 Cheats tab (`port/nsod_menu.cpp`).

### Checked (headless, from the play session's state)
- The pause menu's CHEATS page shows four rows and BACK; INFINITE MONEY turned on with the pad; the coins written to 5,
  and 66 frames later the HUD shows 999 (RAM 999).
- `tests/check_port.sh`: both baselines unchanged (the cheats are off by default). The window build builds.

### Not verified
- Buying in the shop with the cheat on, by a person.
- The F2 Cheats tab's new box, seen in a window.

## 18. Linux (2026-12-08)

The port builds and runs on Linux with the same scripts as on Windows.

### What it took
- **BozoEngine.** Its PS1 disc reader (`runtime/ps1/disc.cpp`) used the Windows C runtime's `_fseeki64` / `_ftelli64`,
  so the PS1 target did not compile on Linux. Its CI never built it: `BOZO_PS1` is off by default. Fixed in
  TheBozos/BozoEngine#269 (`fseeko` / `ftello` off Windows; CI configures with `-DBOZO_PS1=ON` on Ubuntu and Windows),
  released as 0.7.40, which `cmake/bozo_engine.json` now pins.
- **The scripts.** `tools/host.sh`, sourced by `tools/build_port.sh`, `tests/check_port.sh` and `tests/level_sweep.sh`,
  sets what differs: the programs' suffix (`.exe` or none), the Python to run (`python` on Windows, where `python3` can
  be the Store's stub; `python3` on Linux), and on Windows MSYS2's UCRT64 tools on PATH and TEMP in scratch.
  `build_port.sh` configures bozo-recomp's build afresh when `BOZO_ENGINE` names another tree (CMake refused the cache
  of the other one). `.gitattributes` keeps the shell scripts LF: bash on Linux stops at a CR, and a Windows checkout
  read from WSL had them CRLF.
- Nothing in `port/` changed.

### Checked (Ubuntu 26.04 under WSL 2, GCC 15.2, CMake 4.2; scratch on D:)
- BozoEngine with `BOZO_PS1=ON`: 81 tests pass.
- `tools/build_port.sh` and `tests/check_port.sh`: both baselines match, the same files as on Windows (RAM, GTE,
  picture memory and sound digests frame by frame).
- `tools/build_port.sh --window`: the window build runs hidden and muted (Mesa's llvmpipe, OpenGL 4.6), 1,500 frames
  of the level scenario, exit code 0, the same 3,156,973 GTE operations as headless; its capture at frame 1,400 shows
  the forest and the HUD at 1280x960.
- On Windows, the same scripts: both baselines match.
- From the published 0.7.40 (fetched by the pin, `BOZO_ENGINE` unset): on Linux and on Windows, the headless and the
  window builds build, and `tests/check_port.sh` matches both baselines.

### Not verified
- A Linux PC with its own GPU and a shown window, sound and a pad (WSL drew with the CPU, hidden and muted).
- The README's `apt` list on a fresh system (the WSL had what SDL3 needed; the list is Shinobido_WOTN_Recomp's without
  FFmpeg).

## 19. Every level in a window, and smoothing kept inside each texture (2026-12-08)

### The sweep
- All 18 levels started in a shown, muted window (the start level written by `PS1_POKE`, as `tests/level_sweep.sh`
  does), at 1280x720, with every setting off and with 16x smoothing, 8x anti-aliasing and widescreen; captures at
  18, 27, 36 and 45 s. Each level loads its module and runs to the end, exit code 0.
- A trap for such runs: a shown window has a memory card (`memcard1.mcd`), so the front end skips its "no card"
  message and a new game starts loading at frame 716 instead of 795. Writing the start level up to frame 790 then
  wrote into the level's texture data as it loaded (0x801345BC lies inside the buffer the `.JIZ` file is read into,
  from 0x000DB39C): the first pass showed beach and mount2 with scrambled textures and some HUD icons damaged. Not
  the game's nor the engine's: with the write stopped at frame 700, every level is clean (checked headless with and
  without a card). `tests/level_sweep.sh` runs without a card and writes at frame 780, which is right there.

### Seams along mount2's floor, from smoothing
- With 16x smoothing alone, light lines along the floor's tiles in mount2. A PS1 texture page holds many textures
  side by side (there, a dark rock tile beside snow), and the GL scene decodes the whole page with one primitive's
  CLUT; smoothing's levels were made from the whole page, so a distant tile averaged its neighbours in.
- Fixed in BozoEngine (TheBozos/BozoEngine#278, released in 0.7.45): each smoothed polygon carries its texels'
  rectangle in the page, and the shader keeps its footprint inside it, its level no coarser than the rectangle.
  Polygons with different rectangles are no longer merged into one draw (a mount2 frame: 62 draws before, 174 after).

### Checked
- mount2 at the same second, before and after: the seams gone. One hairline is left along one row of tiles, where
  the two rows' vertices do not meet (a vertex of the far row 0.12 pixel off the near row's edge): most likely the
  unsmoothed backdrop seen through that crack, not a texture leak. Wrong: see section 20.
- All 18 levels again with every setting on: no new artefact. The forest boss from the play session's state: the
  same as 0.7.43 but for its animation, its fur still smoothed.
- Pacing: unchanged. A first hell1 run showed 280 pictures late during the boss; run twice more, 8 and 1 (the PC).
- The published 0.7.45: its SHA-256 matches; built with `BOZO_PS1` and `BOZO_APP`, 88 of 88 tests pass.
- The port from the 0.7.45 pin (`BOZO_ENGINE` unset): the headless and window builds build, `tests/check_port.sh`
  matches both baselines, and mount2 with 16x smoothing shows the same floor as the engine branch did.

### Not verified
- The hairline's cause, by a capture of the backdrop alone.
- The levels past their start: the pad script only gets through the menus, so the ninja stands where a level
  starts (the bosses' arenas and the end sequence are reached because those levels start there).
- A diagonal line from the dragon's wing in beach's opening flight, seen once with every setting on and not in the
  runs with one setting at a time (captures fall on different frames).

## 20. mount2's last hairline, and beach's diagonal (2026-12-08)

Both looked at with captures at exact frames (`--capture DIR F1,F2`, after those VBlanks) rather than at seconds,
so runs with different settings show the same picture.

### mount2's hairline: smoothing's coarser levels
- At frame 1080, with 16x smoothing: the line along one row of the floor's tiles. Same frame, with the backdrop
  replaced by magenta: no magenta, so not the backdrop through a crack. Same frame, with the bounded draws sampling
  level 0 only: no line. So the coarser levels still read past the tile.
- Why: the level trilinear reads follows the footprint's major axis (along the tiles, there), but the sample was
  kept inside the tile only by the footprint along each axis; across the tiles the footprint is small, the level's
  texels are not, and they reached the snow beside the tile in the page.
- Fixed in BozoEngine (TheBozos/BozoEngine#280, released in 0.7.46): the sample is also kept half a texel of the
  coarsest level read inside the tile, both ways. Frames 1080 and 1500: the line gone; 88 of 88 tests pass.

### beach's diagonal: the model
- Frames 1060, 1150 and 1200 of the opening flight, with every setting off, with every setting on, and with
  widescreen alone: the line from the dragon's right wing is in all three, at the same place. It is the wing's
  leading edge seen edge-on, the model's geometry, not something a setting adds. Not compared with a console.

### Seen in passing
- mount2 frame 1500: black bands at the bottom right, over the floor. The same with every setting off and with
  smoothing limited to level 0: not from smoothing.
- Looked into: the floor under them is whole (every pixel there covered by its polygons). The bands are one draw of
  untextured quads, all colour 0, drawn after the floor: in that frame's GP0 commands, 81 opaque flat quads
  (`28000000`, not the semi-transparent `2A`), the outline of the yellow creature's three fins laid on the floor, so
  its shadow. The routine that builds these quads (around 0x800170D4) writes 0x28, or 0x2A and its E1 when its
  caller asks for semi-transparency; this caller does not. The ninja's own shadow is a solid black spot the same way
  (forest). So the game's own opaque shadows, drawn as sent; not compared with a console.

### Checked
- The published 0.7.46: its SHA-256 matches.
- The port from the 0.7.46 pin (`BOZO_ENGINE` unset): the headless and window builds build, `tests/check_port.sh`
  matches both baselines, and mount2's frame 1080 with 16x smoothing is the same picture as the engine branch's.

## 21. Every level played for 30 s, headless (2026-12-08)

- `tests/level_sweep.sh` now plays each level once it is under way: from frame 1600, six rounds of 300 frames of
  running (Up), a jump (Cross), turns (Right, Left), three hits (Square), a throw (Circle) and a step back (Down); a
  PNG every 300 frames. Before, the ninja stood where the level starts. Default 3400 frames.
- When the player gets control, headless, without a card: about frame 1000 (forest); the hell levels, beach, tunnel
  and cave open on a cut-scene first, still running at 1500 in some (beach's flight ends near 1750). Hence 1600.
- All 18 from the 0.7.46 pin: each runs 3400 frames, exit code 0, no GPU register access. The play reaches enemies
  and fights (monesext, monesint, catacomb, beach, mountain), the bosses of hell1, hell2, hell3 and mount2, the shop's
  counter, and the credits in endseq; in tunnel the ninja runs into the next area, which loads cave's module.
- The pictures (every 100 frames, by hand): nothing that looks like a fault. Checked closer: icywild's white slab is
  a bank of snow; a dotted line between ice and snow there looks like a gap where polygons meet (a T-junction, as on
  the console); tunnel's and cave's blurred dark masses are the camera close to the rock; black pictures are fades;
  cemetary's dark picture at 2500 is the fade after the ninja loses a life. Not compared with a console.
- The software renderer only: the window's settings (smoothing, widescreen, anti-aliasing) are not in these runs.
