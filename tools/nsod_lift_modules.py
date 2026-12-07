#!/usr/bin/env python3
"""Lift the level code modules of Ninja: Shadow of Darkness with BozoEngine's PS1 module lifter.

  python nsod_lift_modules.py <wadmods dir> <out dir> <BozoEngine dir> [<module natives>]

Each WADS/*.WAD holds a level's code: `<level>.bin` (linked at 0) and `<level>.rel`, this game's own relocation list
(nsod_disc.py wadmods extracts both, outside the repository). The game relocates the module wherever its allocator
put the WAD (NINJA.EXE 0x80019FB0) and calls it at offset 0. relocations() reads the list as the game's relocator
does (docs/RECOMP_NOTES.md section 2) and hands it to tools/ps1/ps1_lift_module.py, which lifts the module against
its base and writes <level>.calls (its calls into NINJA.EXE) for the executable's lift. The optional list of module
natives (port/natives_modules.txt: module, offset, name) names the module functions the port answers: the lift routes
calls to them through the dispatcher.
"""
import glob
import os
import struct
import sys


def relocations(binary, rel):
    """{offset: (kind, K)}: kind word / hi / lo / j; the relocated value is base + K.

    Mirrors the game's relocator: type 0 adds the base to a word; type 1 remembers a `lui` (up to two pending) and is
    followed by an addend word; type 2 is the low half: base + addend (+ the pending lui's own immediate << 16), which
    also fixes the pending lui (with the carry of the signed low half); type 3 adds base >> 2 to a j/jal target field.
    """
    out = {}
    words = struct.unpack_from(f"<{len(rel) // 4}I", rel)
    k = 0
    t0 = t1 = None
    t2 = 0
    while k < len(words):
        w = words[k]
        k += 1
        if w == 0xFFFFFFFF:
            break
        typ, off = w & 3, w & ~3
        if typ == 0:
            out[off] = ("word", struct.unpack_from("<I", binary, off)[0])
        elif typ == 1:
            t2 = words[k]
            k += 1
            if t0 is None:
                t0 = off
            else:
                t1 = off
        elif typ == 2:
            K = t2
            if t0 is not None:
                K = (t2 + (struct.unpack_from("<H", binary, t0)[0] << 16)) & 0xFFFFFFFF
                out[t0] = ("hi", K)
                t0, t1 = t1, None
            t2 = 0
            out[off] = ("lo", K)
        else:
            out[off] = ("j", (struct.unpack_from("<I", binary, off)[0] & 0x3FFFFFF) << 2)
    return out


def main():
    mods, out, engine = sys.argv[1:4]
    natives = {}
    if len(sys.argv) > 4:
        for line in open(sys.argv[4]):
            f = line.split("#")[0].split()
            if len(f) >= 2:
                natives.setdefault(f[0], set()).add(int(f[1], 16))
    sys.path.insert(0, os.path.join(engine, "tools", "ps1"))
    from ps1_lift_module import ModuleLifter
    os.makedirs(out, exist_ok=True)
    for b in sorted(glob.glob(os.path.join(mods, "*.bin"))):
        name = os.path.splitext(os.path.basename(b))[0]
        binary = open(b, "rb").read()
        reloc = relocations(binary + bytes(-len(binary) % 4), open(b[:-4] + ".rel", "rb").read())
        ModuleLifter(name, binary, reloc, externals=natives.get(name, ())).run(out)


if __name__ == "__main__":
    main()
