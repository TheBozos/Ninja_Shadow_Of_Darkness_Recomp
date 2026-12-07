#!/usr/bin/env python3
"""Spike lifter for a level code module: `<level>.bin` (linked at 0) + `<level>.rel` from a WADS/*.WAD.

  python nsod_lift_module.py <name> <bin> <rel> <out dir>

The game relocates the module wherever its allocator put the WAD (NINJA.EXE 0x80019FB0) and calls it at offset 0.
Here the relocation list is replayed once, symbolically, as the game's relocator does it (docs/RECOMP_NOTES.md
section 2): each relocated word, `lui` or low half becomes `base + K`. The module is lifted at offset 0 and every such
constant is emitted as `MB + K`, MB being the base the runtime learns when the game first calls the module. Jumps and
calls that the .rel does not relocate are absolute: they go into NINJA.EXE.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from nsod_mips import Image  # noqa: E402
from nsod_lift import Lifter  # noqa: E402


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


class ModuleLifter(Lifter):
    def __init__(self, name, binary, rel):
        self.size = len(binary)
        binary = binary + bytes(-len(binary) % 4)  # the module's tail is data; pad to whole words
        self.img = img = Image(binary, 0, 0, name)
        self.externals = set()
        self.warn, self.hazards = [], []
        self.reloc = relocations(binary, rel)
        self.name = name
        self.pfx = f"m_{name}_"
        starts = {0}
        for off, (kind, K) in self.reloc.items():
            if kind == "j" and img.ins(off).op == "jal":
                starts.add(K)
        for off, (kind, K) in self.reloc.items():
            if kind in ("word", "lo") and K % 4 == 0 and img.contains(K) and self.plausible(K):
                starts.add(K)
        self.setjmp_points = set()
        # jump tables: `lw rX, lo` whose low half is relocated (the table's address), then relocated words
        self.tables = {}
        for i in img.range():
            if i.op != "jr" or i.rs == 31:
                continue
            for back in range(1, 12):
                p = img.ins(i.addr - 4 * back)
                r = self.reloc.get(p.addr)
                if p.op == "lw" and p.rt == i.rs and r and r[0] == "lo":
                    targets, a = [], r[1]
                    while img.contains(a) and self.reloc.get(a, ("",))[0] == "word" and len(targets) < 512:
                        t = self.reloc[a][1]
                        if abs(t - i.addr) >= 0x4000:
                            break
                        targets.append(t)
                        a += 4
                    if targets:
                        self.tables[i.addr] = targets
                    break
        self.starts = sorted(s for s in starts if img.contains(s))
        self.funcs = {}

    def jtarget(self, i):
        r = self.reloc.get(i.addr)
        if r and r[0] == "j":
            return r[1], True
        return 0x80000000 | ((i.word & 0x3FFFFFF) << 2), False

    def aexpr(self, a):
        return f"(MB + 0x{a:x}u)"

    def run(self, outdir):
        entries = {st: set() for st in self.starts}
        todo = set(self.starts)
        while todo:
            for st in todo:
                self.funcs[st] = self.analyse(st, entries[st])
            todo = set()
            for f in list(self.funcs.values()):
                for t in f["exits"]:
                    o = self.owner(t)
                    if o is not None and t != o and t not in entries[o] and self.img.contains(t):
                        entries[o].add(t)
                        todo.add(o)
        analysed = [self.funcs[st] for st in self.starts]
        bodies = [self.emit(f) for f in analysed]
        # absolute calls and jumps into NINJA.EXE, for its lift (--calls)
        out_calls = set()
        for f in analysed:
            for a in f["seen"]:
                i = self.img.ins(a)
                if i.op in ("j", "jal"):
                    t, internal = self.jtarget(i)
                    if not internal:
                        out_calls.add(t)
        with open(os.path.join(outdir, self.name + ".calls"), "w") as fh:
            fh.write("".join(f"{t:08x}\n" for t in sorted(out_calls)))
        rows = [(st, self.fname(st)) for st in self.starts] + [(e, self.ename(e)) for f in analysed for e in f["entries"]]
        relocated = set()
        for off, (kind, _) in self.reloc.items():
            relocated.add(off)
        ident = [(o, struct.unpack_from("<I", self.img.data, o)[0]) for o in range(0, min(len(self.img.data), 0x2000), 4)
                 if o not in relocated][:48]
        p = self.pfx
        src = [f"// generated by nsod_lift_module.py from {self.name}.bin/.rel: do not commit", '#include "rt.h"',
               '#pragma GCC diagnostic ignored "-Wunused-label"', f"uint32_t g_modbase_{p};", f"#define MB g_modbase_{p}"]
        src += [f"void {n}(Ctx *c);" for _, n in rows]
        src += bodies
        src.append(f"static const FuncEntry {p}table[] = {{")
        src += [f"    {{0x{a:x}u, {n}}}," for a, n in sorted(rows)]
        src.append("};")
        src.append(f"static const uint32_t {p}ident[][2] = {{" + ", ".join(f"{{0x{o:x}u, 0x{w:08x}u}}" for o, w in ident) + "};")
        src.append(f'static const ModuleDesc {p}desc = {{"{self.name}", {len(self.img.data)}u, {p}table, {len(rows)}u, '
                   f"{p}ident, {len(ident)}u, &g_modbase_{p}}};")
        src.append(f"static const bool {p}registered = (rt_register_module(&{p}desc), true);")
        os.makedirs(outdir, exist_ok=True)
        path = os.path.join(outdir, f"mod_{self.name}.cpp")
        text = "\n".join(src) + "\n"
        if not os.path.exists(path) or open(path).read() != text:
            open(path, "w").write(text)
        kinds = {}
        for kind, _ in self.reloc.values():
            kinds[kind] = kinds.get(kind, 0) + 1
        ins = sum(len(f["seen"]) for f in analysed)
        print(f"{self.name}: {len(self.img.data)} bytes, relocations {kinds}, functions {len(self.starts)}, "
              f"entries {len(rows) - len(self.starts)}, instructions {ins}, jump tables {len(self.tables)}, "
              f"load_delay_hazards {len(self.hazards)}, warnings {len(self.warn)}")
        for w in self.warn[:5]:
            print("   ", w)


if __name__ == "__main__":
    name, b, r, out = sys.argv[1:5]
    ModuleLifter(name, open(b, "rb").read(), open(r, "rb").read()).run(out)
