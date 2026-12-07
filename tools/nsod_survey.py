#!/usr/bin/env python3
"""Static survey of a PS-X EXE: functions, BIOS calls, hardware registers, GTE use, string references.

  python nsod_survey.py <exe> [--bios] [--hw] [--gte] [--strings] [--func ADDR]

BIOS function names follow the public psx-spx "BIOS Function Summary" (A0/B0/C0 tables).
"""
import argparse
import collections
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from nsod_mips import Image, REG  # noqa: E402

BIOS = {
    0xA0: {0x00: "FileOpen", 0x01: "FileSeek", 0x02: "FileRead", 0x03: "FileWrite", 0x04: "FileClose",
           0x05: "FileIoctl", 0x06: "exit", 0x13: "setjmp", 0x14: "longjmp", 0x15: "strcat", 0x17: "strcmp",
           0x19: "strcpy", 0x1B: "strlen", 0x25: "toupper", 0x26: "tolower", 0x28: "bzero", 0x2A: "memcpy",
           0x2B: "memset", 0x2C: "memmove", 0x2F: "rand", 0x30: "srand", 0x33: "malloc", 0x34: "free",
           0x37: "calloc", 0x38: "realloc", 0x39: "InitHeap", 0x3F: "printf", 0x41: "LoadTest", 0x42: "Load",
           0x43: "Exec", 0x44: "FlushCache", 0x49: "GPU_cw", 0x4A: "GPU_cwp", 0x4B: "send_gpu_linked_list",
           0x51: "LoadExec", 0x55: "_bu_init", 0x56: "_96_remove", 0x70: "_bu_init", 0x71: "_96_init",
           0x72: "_96_remove", 0x78: "CdAsyncSeekL", 0x7C: "CdAsyncGetStatus", 0x7E: "CdAsyncReadSector",
           0x81: "CdAsyncSetMode", 0x95: "CdInitSubFunc", 0x96: "AddCDROMDevice", 0x97: "AddMemCardDevice",
           0x9C: "SetConf", 0x9D: "GetConf", 0x9F: "SetMemSize", 0xA0: "WarmBoot", 0xA2: "EnqueueCdIntr",
           0xA3: "DequeueCdIntr", 0xA4: "CdGetLbn", 0xA5: "CdReadSector", 0xA6: "CdGetStatus",
           0xAB: "_card_info", 0xAC: "_card_load", 0xB4: "GetSystemInfo"},
    0xB0: {0x00: "alloc_kernel_memory", 0x01: "free_kernel_memory", 0x02: "init_timer", 0x03: "get_timer",
           0x04: "enable_timer_irq", 0x05: "disable_timer_irq", 0x06: "restart_timer", 0x07: "DeliverEvent",
           0x08: "OpenEvent", 0x09: "CloseEvent", 0x0A: "WaitEvent", 0x0B: "TestEvent", 0x0C: "EnableEvent",
           0x0D: "DisableEvent", 0x0E: "OpenThread", 0x0F: "CloseThread", 0x10: "ChangeThread", 0x12: "InitPad",
           0x13: "StartPad", 0x14: "StopPad", 0x17: "ReturnFromException", 0x18: "ResetEntryInt",
           0x19: "HookEntryInt", 0x20: "UnDeliverEvent", 0x32: "FileOpen", 0x33: "FileSeek", 0x34: "FileRead",
           0x35: "FileWrite", 0x36: "FileClose", 0x37: "FileIoctl", 0x38: "exit", 0x3F: "puts", 0x40: "cd",
           0x41: "format", 0x42: "firstfile", 0x43: "nextfile", 0x44: "FileRename", 0x45: "FileDelete",
           0x46: "FileUndelete", 0x47: "AddDevice", 0x48: "RemoveDevice", 0x4A: "InitCard", 0x4B: "StartCard",
           0x4C: "StopCard", 0x4D: "_card_info_subfunc", 0x4E: "write_card_sector", 0x4F: "read_card_sector",
           0x50: "allow_new_card", 0x51: "Krom2RawAdd", 0x54: "GetLastError", 0x55: "GetLastFileError",
           0x56: "GetC0Table", 0x57: "GetB0Table", 0x58: "get_bu_callback_port", 0x5B: "ChangeClearPad",
           0x5C: "get_card_status", 0x5D: "wait_card_status"},
    0xC0: {0x00: "EnqueueTimerAndVblankIrqs", 0x01: "EnqueueSyscallHandler", 0x02: "SysEnqIntRP",
           0x03: "SysDeqIntRP", 0x07: "InstallExceptionHandlers", 0x08: "SysInitMemory", 0x0A: "ChangeClearRCnt",
           0x0C: "InitDefInt", 0x0D: "SetIrqAutoAck", 0x12: "InstallDevices", 0x1B: "KernelRedirect",
           0x1C: "AdjustA0Table"},
}

# I/O ports, from psx-spx "Memory Map" / "I/O Map" (base 0x1F801000)
HW = [(0x1F801000, 0x1F801024, "memctrl"), (0x1F801040, 0x1F801060, "pad/memcard SIO0"),
      (0x1F801060, 0x1F801064, "RAM_SIZE"), (0x1F801070, 0x1F801078, "IRQ (I_STAT/I_MASK)"),
      (0x1F801080, 0x1F801100, "DMA"), (0x1F801100, 0x1F801130, "root counters"),
      (0x1F801800, 0x1F801804, "CD-ROM"), (0x1F801810, 0x1F801818, "GPU (GP0/GP1)"),
      (0x1F801820, 0x1F801828, "MDEC"), (0x1F801C00, 0x1F802000, "SPU"), (0x1F802000, 0x1F803000, "expansion 2"),
      (0x1F800000, 0x1F800400, "scratchpad"), (0xFFFE0130, 0xFFFE0134, "cache control")]


def hw_name(a):
    for lo, hi, n in HW:
        if lo <= a < hi:
            return n
    return None


class Survey:
    def __init__(self, img):
        self.img = img
        self.calls = collections.defaultdict(set)  # target -> callers
        for i in img.range():
            if i.op == "jal" and img.contains(i.target):
                self.calls[i.target].add(i.addr)
        self.funcs = sorted(set(self.calls) | {img.entry})

    def func_of(self, a):
        import bisect
        k = bisect.bisect_right(self.funcs, a) - 1
        return self.funcs[k] if k >= 0 else None

    def bios_stubs(self):
        """{stub addr: (table, number)} for `li t2,T ; jr t2 ; li t1,N` in either order."""
        out = {}
        img = self.img
        for i in img.range():
            if i.op == "addiu" and i.rs == 0 and i.rt == 10 and i.imm in (0xA0, 0xB0, 0xC0):
                nxt = img.ins(i.addr + 4)
                if nxt.op == "jr" and nxt.rs == 10:
                    num = img.ins(i.addr + 8)
                    if num.op == "addiu" and num.rs == 0 and num.rt == 9:
                        out[i.addr] = (i.imm, num.imm)
        return out

    def const_refs(self):
        """(addr, value, kind) for lui/addiu|ori and lui/load|store pairs in a small window (simple tracking)."""
        img, out = self.img, []
        hi = {}
        for i in img.range():
            if i.op == "lui":
                hi[i.rt] = (i.imm << 16, i.addr)
                continue
            if i.op in ("j", "jr", "jal", "jalr") or i.op in ("beq", "bne"):
                pass
            src = hi.get(i.rs)
            if src and i.addr - src[1] <= 64:
                base = src[0]
                if i.op in ("addiu", "addi"):
                    out.append((i.addr, (base + i.simm) & 0xFFFFFFFF, "addr"))
                elif i.op == "ori":
                    out.append((i.addr, base | i.imm, "addr"))
                elif i.op[:2] in ("lb", "lh", "lw", "sb", "sh", "sw") or i.op in ("lwc2", "swc2"):
                    out.append((i.addr, (base + i.simm) & 0xFFFFFFFF, i.op))
            # a register written by anything other than its lui pair loses its tracked value
            dst = None
            if i.op in ("addiu", "addi", "ori", "andi", "xori", "slti", "sltiu", "lui") or i.op[:1] == "l":
                dst = i.rt
            elif i.op in ("addu", "subu", "or", "and", "sll", "srl", "sra", "slt", "sltu", "mfhi", "mflo", "jalr",
                          "nor", "xor", "sllv", "srlv", "srav", "add", "sub"):
                dst = i.rd
            if dst is not None and dst in hi and not (i.op == "lui"):
                del hi[dst]
            if i.op == "jal":
                hi.clear()
        return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("exe")
    ap.add_argument("--bios", action="store_true")
    ap.add_argument("--hw", action="store_true")
    ap.add_argument("--gte", action="store_true")
    ap.add_argument("--strings", action="store_true")
    ap.add_argument("--census", action="store_true")
    a = ap.parse_args()
    img = Image.from_exe(a.exe)
    s = Survey(img)
    print(f"# {os.path.basename(a.exe)}: {len(img.data)} bytes at {img.base:08x}, entry {img.entry:08x}, "
          f"{len(s.funcs)} jal targets")
    if a.census:
        c = collections.Counter(i.op for i in img.range())
        print(" ".join(f"{k}:{v}" for k, v in c.most_common()))
    if a.bios:
        stubs = s.bios_stubs()
        print(f"## BIOS call stubs: {len(stubs)}")
        for st, (t, n) in sorted(stubs.items(), key=lambda kv: kv[1]):
            name = BIOS[t].get(n, "?")
            callers = s.calls.get(st, set())
            print(f"  {st:08x}  {t:02X}:{n:02X} {name:28s} callers {len(callers)}"
                  + (" " + " ".join(f"{c:08x}" for c in sorted(callers)[:6]) if callers else ""))
        sysc = [i for i in img.range() if i.op == "syscall"]
        print(f"## syscall instructions: {len(sysc)} at " + " ".join(f"{i.addr:08x}" for i in sysc[:12]))
    if a.hw:
        per = collections.defaultdict(lambda: collections.defaultdict(set))
        for addr, v, kind in s.const_refs():
            n = hw_name(v)
            if n and kind != "addr":
                per[n][v].add(s.func_of(addr))
            elif n and kind == "addr" and n != "scratchpad":
                per[n + " (address taken)"][v].add(s.func_of(addr))
        print("## hardware registers (direct lui+offset accesses)")
        for n in sorted(per):
            fs = set().union(*per[n].values())
            print(f"  {n}: regs " + " ".join(f"{r:08x}" for r in sorted(per[n])) + f"  in {len(fs)} funcs: "
                  + " ".join(f"{f:08x}" for f in sorted(fs)[:10]))
    if a.gte:
        c = collections.Counter()
        fs = collections.Counter()
        for i in img.range():
            if i.cop == 2 or i.op in ("lwc2", "swc2"):
                c[i.op] += 1
                fs[s.func_of(i.addr)] += 1
        print(f"## GTE: {sum(c.values())} instructions in {len(fs)} functions")
        print("  " + " ".join(f"{k}:{v}" for k, v in c.most_common()))
    if a.strings:
        seen = collections.defaultdict(set)
        for addr, v, kind in s.const_refs():
            if kind == "addr":
                st = img.cstr(v)
                if st and len(st) >= 4:
                    seen[(v, st)].add(s.func_of(addr))
        print("## strings referenced from code")
        for (v, st), fs in sorted(seen.items()):
            print(f"  {v:08x} {st[:60]!r:64s} from " + " ".join(f"{f:08x}" for f in sorted(fs)[:6]))


if __name__ == "__main__":
    main()
