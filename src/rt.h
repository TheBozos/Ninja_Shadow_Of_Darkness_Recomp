// nsod spike runtime: what lifted code sees. One guest CPU (R3000A) context, the PS1 memory map, the dispatcher.
// Memory map (psx-spx "Memory Map"): 2 MB RAM mirrored up to 8 MB in KUSEG/KSEG0/KSEG1, 1 KB scratchpad at
// 0x1F800000, I/O at 0x1F801000-0x1F802FFF. Everything else reads 0 and is logged.
#pragma once
#include <cstdint>
#include <cstring>

struct Ctx
{
    uint32_t r[32];
    uint32_t hi, lo;
    uint32_t pc;       // set only where the runtime needs it (syscall, break, logging)
    uint32_t fn;       // the guest function running (for logs)
    int32_t budget;    // checkpoints left before the runtime's next event check
    uint64_t gte_ops;
    uint64_t ticks;
};

using Fn = void (*)(Ctx *);
// Which guest function is running, for the logs (restored on return and on unwinding)
extern uint32_t g_fnStack[1024];
extern uint32_t g_fnDepth;
struct FnScope
{
    Ctx *c;
    uint32_t prev;
    FnScope(Ctx *ctx, uint32_t a) : c(ctx), prev(ctx->fn)
    {
        c->fn = a;
        if (g_fnDepth < 1024) g_fnStack[g_fnDepth] = a;
        ++g_fnDepth;
    }
    ~FnScope()
    {
        c->fn = prev;
        --g_fnDepth;
    }
};
struct FuncEntry
{
    uint32_t addr;
    Fn fn;
};

constexpr uint32_t kRamSize = 2u * 1024u * 1024u;
extern uint8_t g_ram[kRamSize];
extern uint8_t g_scratch[1024];

uint32_t io_read(uint32_t addr, int size);
void io_write(uint32_t addr, uint32_t v, int size);

inline uint8_t *host_ptr(uint32_t a)
{
    const uint32_t p = a & 0x1FFFFFFFu;
    if (p < 0x800000u)
        return g_ram + (p & (kRamSize - 1));
    if ((p & ~0x3FFu) == 0x1F800000u)
        return g_scratch + (p & 0x3FFu);
    return nullptr;
}

#define NSOD_RD(T, NAME)                                                                                               \
    inline uint32_t NAME(uint32_t a)                                                                                   \
    {                                                                                                                  \
        if (uint8_t *p = host_ptr(a))                                                                                  \
        {                                                                                                              \
            T v;                                                                                                       \
            std::memcpy(&v, p, sizeof(T));                                                                             \
            return v;                                                                                                  \
        }                                                                                                              \
        return io_read(a, sizeof(T));                                                                                  \
    }
#define NSOD_WR(T, NAME)                                                                                               \
    inline void NAME(uint32_t a, uint32_t v)                                                                           \
    {                                                                                                                  \
        if (uint8_t *p = host_ptr(a))                                                                                  \
        {                                                                                                              \
            T t = (T)v;                                                                                                \
            std::memcpy(p, &t, sizeof(T));                                                                             \
            return;                                                                                                    \
        }                                                                                                              \
        io_write(a, v, sizeof(T));                                                                                     \
    }
NSOD_RD(uint8_t, rd8)
NSOD_RD(uint16_t, rd16)
NSOD_RD(uint32_t, rd32)
NSOD_WR(uint8_t, wr8)
NSOD_WR(uint16_t, wr16)
NSOD_WR(uint32_t, wr32)

// Unaligned word access (little-endian: lwl fills the high bytes, lwr the low ones)
inline uint32_t rt_lwl(uint32_t a, uint32_t old)
{
    const uint32_t w = rd32(a & ~3u), k = a & 3u;
    const uint32_t sh = (3 - k) * 8;
    return k == 3 ? w : (old & (0xFFFFFFFFu >> ((k + 1) * 8))) | (w << sh);
}
inline uint32_t rt_lwr(uint32_t a, uint32_t old)
{
    const uint32_t w = rd32(a & ~3u), k = a & 3u;
    return k == 0 ? w : (old & ~(0xFFFFFFFFu >> (k * 8))) | (w >> (k * 8));
}
inline void rt_swl(uint32_t a, uint32_t v)
{
    const uint32_t k = a & 3u, w = rd32(a & ~3u);
    const uint32_t keep = k == 3 ? 0u : (0xFFFFFFFFu << ((k + 1) * 8));
    wr32(a & ~3u, (w & keep) | (v >> ((3 - k) * 8)));
}
inline void rt_swr(uint32_t a, uint32_t v)
{
    const uint32_t k = a & 3u, w = rd32(a & ~3u);
    const uint32_t keep = k == 0 ? 0u : (0xFFFFFFFFu >> ((4 - k) * 8));
    wr32(a & ~3u, (w & keep) | (v << (k * 8)));
}

// R3000A division: no exception; division by zero and the 0x80000000 / -1 case give fixed results.
inline void rt_div(Ctx *c, uint32_t s, uint32_t t)
{
    const int32_t a = (int32_t)s, b = (int32_t)t;
    if (b == 0) { c->lo = a >= 0 ? 0xFFFFFFFFu : 1u; c->hi = s; }
    else if (s == 0x80000000u && b == -1) { c->lo = 0x80000000u; c->hi = 0; }
    else { c->lo = (uint32_t)(a / b); c->hi = (uint32_t)(a % b); }
}
inline void rt_divu(Ctx *c, uint32_t s, uint32_t t)
{
    if (t == 0) { c->lo = 0xFFFFFFFFu; c->hi = s; }
    else { c->lo = s / t; c->hi = s % t; }
}

// Control flow and services
void rt_call(Ctx *c, uint32_t target); // a call (jal to an address with no function, jalr, BIOS vectors)
void rt_jump(Ctx *c, uint32_t target); // a jump leaving the function: a tail call
void rt_events(Ctx *c);                // VSync and interrupts, when the budget runs out
inline void rt_tick(Ctx *c)
{
    ++c->ticks;
    if (--c->budget <= 0)
        rt_events(c);
}
void rt_syscall(Ctx *c);
void rt_break(Ctx *c, uint32_t code);
uint32_t rt_mfc0(Ctx *c, uint32_t r);
void rt_mtc0(Ctx *c, uint32_t r, uint32_t v);
void rt_rfe(Ctx *c);
void rt_log(const char *fmt, ...);

// GTE (gte.cpp)
uint32_t gte_read_data(Ctx *c, uint32_t r);
void gte_write_data(Ctx *c, uint32_t r, uint32_t v);
uint32_t gte_read_ctrl(Ctx *c, uint32_t r);
void gte_write_ctrl(Ctx *c, uint32_t r, uint32_t v);
void gte_command(Ctx *c, uint32_t cmd);
void gte_reset();
uint32_t gte_state_hash();

// Native answers to guest functions (src/overrides.txt): looked up by rt_call before the lifted code
void rt_override(uint32_t addr, Fn fn, const char *name);
void libcd_install(); // libcd.cpp
