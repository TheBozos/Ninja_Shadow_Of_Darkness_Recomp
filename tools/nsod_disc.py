#!/usr/bin/env python3
"""Read-only reader for a PS1 .cue/.bin disc set (raw 2352-byte sectors).

Nothing is extracted into the repository. Commands:
  tracks   the .cue's tracks: mode, first LBA, length
  ls       the ISO 9660 file list (recursive), with LBA, size and XA attributes
  exe      the boot executable from SYSTEM.CNF: PS-X EXE header and SHA-1 (checked against EXPECTED_EXE_SHA1)
  sectors  a census of the data track's sector modes/forms and XA submodes (finds streamed XA/STR data)
  dump     write one file's user data to a path OUTSIDE the repository (for local analysis only)

Written from the ISO 9660 / ECMA-119 standard, the CD-ROM XA (Green Book) sector layout and the PS-X EXE header
layout in the public psx-spx hardware notes.
"""
import argparse
import hashlib
import os
import re
import struct
import sys

RAW = 2352
SYNC = bytes([0x00] + [0xFF] * 10 + [0x00])

# SHA-1 of the two executables on the USA disc (SLUS-00435), from the first survey, 2026-12-07.
# SLUS_004.35 is the boot loader (plays the FMVs, then loads NINJA.EXE); NINJA.EXE is the game.
EXPECTED_SHA1 = {
    "SLUS_004.35": "b1ff5c3613b305ac67681331b7dbf6420b091195",
    "NINJA.EXE": "2cdc31de1dfbb26332c03cd08300ca8dbb7ef2b6",
}


class Track:
    def __init__(self, number, mode, path):
        self.number, self.mode, self.path = number, mode, path
        self.indexes = {}
        self.size = os.path.getsize(path)
        self.sectors = self.size // RAW
        self.start_lba = 0  # absolute, filled by Disc


class Disc:
    def __init__(self, cue):
        self.cue = cue
        base = os.path.dirname(os.path.abspath(cue))
        self.tracks = []
        cur_file = None
        with open(cue, encoding="latin-1") as f:
            for line in f:
                line = line.strip()
                m = re.match(r'FILE "(.*)" BINARY', line)
                if m:
                    cur_file = os.path.join(base, m.group(1))
                    continue
                m = re.match(r"TRACK (\d+) (\S+)", line)
                if m:
                    self.tracks.append(Track(int(m.group(1)), m.group(2), cur_file))
                    continue
                m = re.match(r"INDEX (\d+) (\d+):(\d+):(\d+)", line)
                if m:
                    mm, ss, ff = int(m.group(2)), int(m.group(3)), int(m.group(4))
                    self.tracks[-1].indexes[int(m.group(1))] = (mm * 60 + ss) * 75 + ff
        lba = 0
        for t in self.tracks:
            t.start_lba = lba
            lba += t.sectors
        self.data = self.tracks[0]
        assert self.data.mode == "MODE2/2352", self.data.mode
        self._fh = open(self.data.path, "rb")

    # -- sectors of the data track ------------------------------------------------------------------------------
    def raw(self, lba):
        self._fh.seek(lba * RAW)
        s = self._fh.read(RAW)
        if len(s) != RAW:
            raise EOFError(lba)
        return s

    @staticmethod
    def parse(s):
        """(mode, form, submode, user_data) of one raw sector."""
        if s[:12] != SYNC:
            return (None, None, None, s)
        mode = s[15]
        if mode == 1:
            return (1, 1, 0, s[16:16 + 2048])
        if mode == 2:
            sub = s[16:20]
            submode = sub[2]
            if submode & 0x20:  # form 2
                return (2, 2, submode, s[24:24 + 2324])
            return (2, 1, submode, s[24:24 + 2048])
        return (mode, None, None, s[16:])

    def user(self, lba):
        return self.parse(self.raw(lba))[3][:2048]

    def read_extent(self, lba, size):
        out = bytearray()
        n = (size + 2047) // 2048
        for i in range(n):
            out += self.user(lba + i)
        return bytes(out[:size])

    # -- ISO 9660 -----------------------------------------------------------------------------------------------
    def pvd(self):
        d = self.user(16)
        assert d[0] == 1 and d[1:6] == b"CD001", "no primary volume descriptor at LBA 16"
        return d

    @staticmethod
    def dirrec(rec):
        ln = rec[0]
        lba = struct.unpack_from("<I", rec, 2)[0]
        size = struct.unpack_from("<I", rec, 10)[0]
        y, mo, d, h, mi, se = rec[18:24]
        flags = rec[25]
        nlen = rec[32]
        name = rec[33:33 + nlen]
        su_off = 33 + nlen + (1 - nlen % 2)
        su = rec[su_off:ln]
        xa_attr = None
        if len(su) >= 14 and su[6:8] == b"XA":
            xa_attr = struct.unpack_from(">H", su, 4)[0]
        return dict(lba=lba, size=size, flags=flags, name=name, xa=xa_attr,
                    date=f"{1900 + y:04d}-{mo:02d}-{d:02d} {h:02d}:{mi:02d}:{se:02d}")

    def walk(self, lba=None, size=None, path=""):
        if lba is None:
            root = self.dirrec(self.pvd()[156:156 + 34])
            lba, size = root["lba"], root["size"]
        data = self.read_extent(lba, size)
        off = 0
        while off < len(data):
            ln = data[off]
            if ln == 0:
                off = (off // 2048 + 1) * 2048
                continue
            r = self.dirrec(data[off:off + ln])
            off += ln
            if r["name"] in (b"\x00", b"\x01"):
                continue
            name = r["name"].decode("latin-1")
            full = f"{path}/{name}"
            if r["flags"] & 2:
                yield dict(r, path=full + "/", dir=True)
                yield from self.walk(r["lba"], r["size"], full)
            else:
                yield dict(r, path=full, dir=False)

    def find(self, name):
        want = name.upper().lstrip("\\/").replace("\\", "/")
        if ";" not in want:
            want += ";1"
        for e in self.walk():
            if not e["dir"] and e["path"].lstrip("/").upper() == want:
                return e
        raise FileNotFoundError(name)

    def system_cnf(self):
        return self.read_extent(**{k: v for k, v in self.find("SYSTEM.CNF").items() if k in ("lba", "size")}).decode(
            "latin-1")

    def boot_name(self):
        m = re.search(r"BOOT\s*=\s*cdrom:\\?([^\s;]+)", self.system_cnf(), re.I)
        return m.group(1)


def xa_desc(a):
    if a is None:
        return ""
    bits = []
    if a & 0x0800: bits.append("form1")
    if a & 0x1000: bits.append("form2")
    if a & 0x2000: bits.append("interleaved")
    if a & 0x4000: bits.append("cdda")
    if a & 0x8000: bits.append("dir")
    return ",".join(bits)


def exe_header(data):
    if data[:8] != b"PS-X EXE":
        return None
    w = lambda o: struct.unpack_from("<I", data, o)[0]
    return dict(pc=w(0x10), gp=w(0x14), text=w(0x18), text_size=w(0x1C), data=w(0x20), data_size=w(0x24),
                bss=w(0x28), bss_size=w(0x2C), sp_base=w(0x30), sp_off=w(0x34),
                marker=data[0x4C:0x80].split(b"\x00")[0].decode("latin-1"))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cue")
    ap.add_argument("cmd", choices=["tracks", "ls", "exe", "sectors", "dump", "wadmods"])
    ap.add_argument("args", nargs="*")
    a = ap.parse_args()
    disc = Disc(a.cue)

    if a.cmd == "tracks":
        for t in disc.tracks:
            secs = t.sectors / 75
            print(f"{t.number:2d} {t.mode:11s} lba {t.start_lba:7d} sectors {t.sectors:6d} "
                  f"{int(secs // 60):2d}:{secs % 60:05.2f}  pregap {t.indexes.get(1, 0)}")
    elif a.cmd == "ls":
        total = 0
        for e in disc.walk():
            if not e["dir"]:
                total += e["size"]
            print(f"{e['lba']:7d} {e['size']:10d} {e['date']} {xa_desc(e['xa']):22s} {e['path']}")
        print(f"# {total} bytes in files")
    elif a.cmd == "exe":
        print(disc.system_cnf().strip())
        bad = False
        for name in (disc.boot_name(), "NINJA.EXE"):
            e = disc.find(name)
            data = disc.read_extent(e["lba"], e["size"])
            h = exe_header(data)
            sha = hashlib.sha1(data).hexdigest()
            print(f"file {e['path']} lba {e['lba']} size {e['size']}")
            for k, v in h.items():
                print(f"  {k:9s} {v:#010x}" if isinstance(v, int) else f"  {k:9s} {v}")
            want = EXPECTED_SHA1.get(name.upper().split(";")[0])
            ok = sha == want
            bad |= not ok
            print(f"  sha1      {sha}  {'OK' if ok else 'MISMATCH (expected ' + str(want) + ')'}")
        if bad:
            print("not the supported USA disc (SLUS-00435)", file=sys.stderr)
            sys.exit(2)
    elif a.cmd == "sectors":
        # census of the data track, and which files hold form-2 / XA audio / video sectors
        files = sorted((e for e in disc.walk() if not e["dir"]), key=lambda e: e["lba"])
        census, per_file = {}, {}
        j = 0
        for lba in range(disc.data.sectors):
            mode, form, sub, _ = disc.parse(disc.raw(lba))
            key = (mode, form, sub & 0x0E if sub is not None else None)  # video/audio/data bits
            census[key] = census.get(key, 0) + 1
            while j + 1 < len(files) and files[j + 1]["lba"] <= lba:
                j += 1
            f = files[j]
            if f["lba"] <= lba < f["lba"] + (f["size"] + 2047) // 2048 and form == 2:
                k = (f["path"], sub & 0x0E)
                per_file[k] = per_file.get(k, 0) + 1
        for k, v in sorted(census.items(), key=str):
            print("mode", k[0], "form", k[1], "submode bits(video=2,audio=4,data=8)", k[2], ":", v)
        for (p, s), v in sorted(per_file.items()):
            print(f"form2 in {p}: submode {s:#x} x{v}")
    elif a.cmd == "wadmods":
        # the code module (<name>.bin + <name>.rel) of every WADS/*.WAD, written OUTSIDE the repository
        out = a.args[0]
        here = os.path.abspath(os.path.dirname(__file__) + "/..")
        if os.path.abspath(out).lower().startswith(here.lower()):
            sys.exit("refusing to write game data inside the repository")
        os.makedirs(out, exist_ok=True)
        for e in disc.walk():
            if e["dir"] or not e["path"].upper().startswith("/WADS/"):
                continue
            b = disc.read_extent(e["lba"], e["size"])
            n = struct.unpack_from("<I", b, 0)[0]
            data = 8 + 64 * n
            for k in range(n):
                size, off = struct.unpack_from("<II", b, 8 + 64 * k)
                name = b[16 + 64 * k:16 + 64 * k + 56].split(b"\x00")[0].decode("latin-1")
                if name.lower().endswith((".bin", ".rel")):
                    with open(os.path.join(out, name.lower()), "wb") as f:
                        f.write(b[data + off:data + off + size])
        print(f"modules written to {out}")
    elif a.cmd == "dump":
        name, out = a.args
        here = os.path.abspath(os.path.dirname(__file__) + "/..")
        if os.path.abspath(out).lower().startswith(here.lower()):
            sys.exit("refusing to write game data inside the repository")
        e = disc.find(name)
        with open(out, "wb") as f:
            f.write(disc.read_extent(e["lba"], e["size"]))
        print(f"wrote {e['size']} bytes to {out}")


if __name__ == "__main__":
    main()
