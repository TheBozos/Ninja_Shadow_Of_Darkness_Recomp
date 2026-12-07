// Native libcd for the spike: the game's CD calls answered from the player's .bin/.cue, with no CD controller model.
// Entry points identified by behaviour (docs/RECOMP_NOTES.md section 4); command numbers and result layouts from
// psx-spx "CDROM Controller Command Summary". Reads complete at once. CD-DA play is tracked (which track, where),
// not mixed: the spike is mute.
#include "rt.h"
#include "disc.h"
#include <cstdio>

namespace
{
    uint32_t g_pos = 0;        // current Setloc position, absolute LBA (MSF - 150)
    uint8_t g_mode = 0;
    bool g_playing = false;
    uint32_t g_playStart = 0, g_playFrame = 0;
    uint64_t g_sectorsRead = 0, g_reads = 0;

    uint8_t bcd(uint32_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
    uint32_t unbcd(uint8_t b) { return (b >> 4) * 10 + (b & 15); }
    uint8_t stat() { return 0x02 | (g_playing ? 0x80 : 0); }

    int trackOf(uint32_t lba)
    {
        int t = 1;
        for (size_t k = 2; k <= disc_track_count(); ++k)
            if (lba + 150 >= disc_track_start(k)) t = (int)k;
        return t;
    }

    void command(Ctx *c, uint32_t com, uint32_t param, uint32_t result)
    {
        auto res = [&](int i, uint8_t v) { if (result) wr8(result + i, v); };
        switch (com)
        {
        case 0x01: break; // Getstat
        case 0x02:        // Setloc
            if (param)
                g_pos = (unbcd((uint8_t)rd8(param)) * 60 + unbcd((uint8_t)rd8(param + 1))) * 75 + unbcd((uint8_t)rd8(param + 2)) - 150;
            break;
        case 0x03: // Play
            if (param)
                g_pos = (unbcd((uint8_t)rd8(param)) * 60 + unbcd((uint8_t)rd8(param + 1))) * 75 + unbcd((uint8_t)rd8(param + 2)) - 150;
            g_playing = true;
            g_playStart = g_pos;
            rt_log("CD-DA: Play at LBA %u = track %d (mode %02x)", g_pos, trackOf(g_pos), g_mode);
            break;
        case 0x09: case 0x08: g_playing = false; break; // Pause, Stop
        case 0x0E: if (param) g_mode = (uint8_t)rd8(param); break; // Setmode
        case 0x13: res(1, 1); res(2, bcd((uint32_t)disc_track_count())); break; // GetTN
        case 0x14: { // GetTD
            const uint32_t t = param ? unbcd((uint8_t)rd8(param)) : 0;
            const uint32_t msf = t == 0 ? disc_track_start(disc_track_count() + 1) + 150 : disc_track_start(t) + 150;
            res(1, bcd(msf / 75 / 60)); res(2, bcd(msf / 75 % 60));
            break;
        }
        case 0x11: { // GetlocP: track, index, relative MSF, absolute MSF (the drive's position while playing)
            const uint32_t abs = g_pos + 150;
            const int t = trackOf(g_pos);
            const uint32_t rel = g_pos + 150 - disc_track_start(t) ;
            res(0, bcd(t)); res(1, 1);
            res(2, bcd(rel / 75 / 60)); res(3, bcd(rel / 75 % 60)); res(4, bcd(rel % 75));
            res(5, bcd(abs / 75 / 60)); res(6, bcd(abs / 75 % 60)); res(7, bcd(abs % 75));
            return; // no status byte first
        }
        case 0x15: case 0x16: break; // SeekL, SeekP
        case 0x0A: case 0x0B: case 0x0C: case 0x0D: break; // Init, Mute, Demute, Setfilter
        case 0x06: case 0x1B: break; // ReadN/ReadS: CdRead does the transfer
        default:
            rt_log("CdControl: command %02x not answered (param %08x) from fn %08x", com, param, c->fn);
        }
        res(0, stat());
    }

    void CdInit(Ctx *c) { c->r[2] = 1; }
    void CdControl(Ctx *c) { command(c, c->r[4] & 0xFF, c->r[5], c->r[6]); c->r[2] = 1; }
    void CdControlF(Ctx *c) { command(c, c->r[4] & 0xFF, c->r[5], 0); c->r[2] = 1; }
    void CdSync(Ctx *c) { if (c->r[5]) wr8(c->r[5], stat()); c->r[2] = 2; }  // CdlComplete
    void CdReady(Ctx *c) { if (c->r[5]) wr8(c->r[5], stat()); c->r[2] = 2; } // CdlComplete
    // CdRead(sectors, buf, mode): 2048 bytes a sector (mode bit 0x20 would ask for 2340: not used by this game)
    void CdRead(Ctx *c)
    {
        const uint32_t n = c->r[4], buf = c->r[5], mode = c->r[6];
        if (mode & 0x20)
            rt_log("CdRead: 2340-byte sectors asked (mode %02x): not answered", mode);
        uint8_t sec[2048];
        for (uint32_t i = 0; i < n; ++i)
        {
            if (!disc_read_user(g_pos + i, sec))
            {
                rt_log("CdRead: LBA %u out of the disc", g_pos + i);
                break;
            }
            for (uint32_t k = 0; k < 2048; k += 4)
                wr32(buf + i * 2048 + k, sec[k] | (sec[k + 1] << 8) | (sec[k + 2] << 16) | ((uint32_t)sec[k + 3] << 24));
        }
        ++g_reads;
        g_sectorsRead += n;
        if (g_reads <= 64)
            rt_log("CdRead: %u sectors at LBA %u to %08x", n, g_pos, buf);
        g_pos += n;
        g_playing = false;
        c->r[2] = 1;
    }
    void CdReadSync(Ctx *c) { if (c->r[5]) wr8(c->r[5], stat()); c->r[2] = 0; } // nothing left to read
}

void libcd_install()
{
    rt_override(0x8005b100, CdInit, "CdInit");
    rt_override(0x8005c6dc, CdControl, "CdControl");
    rt_override(0x8005c478, CdControlF, "CdControlF");
    rt_override(0x8005c418, CdSync, "CdSync");
    rt_override(0x8005c438, CdReady, "CdReady");
    rt_override(0x8005bac8, CdRead, "CdRead");
    rt_override(0x8005bbd8, CdReadSync, "CdReadSync");
}
