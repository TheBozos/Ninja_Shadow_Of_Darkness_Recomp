// The port's own options in the game's pause menu, drawn by the game's own functions, no overlay window
// (docs/RECOMP_NOTES.md section 12).
//
// NINJA.EXE's pause (0x8001B4C8) is a loop of its own: each turn it reads the pad, calls 0x8001BA60(last row) for the
// cursor and the two volumes, and draws the menu with 0x8001BE60 (its rows through the text function 0x800180A0, the
// PAUSED title through 0x80051A9C, the box through 0x8001C21C and the rectangle function 0x80051A28). Cross acts on its
// release: row 0 goes back to the game, row 3 asks before quitting to the title; any other row does nothing. These
// three functions are answered here (port/natives.txt routes every call to them): the same rows, then VIDEO, CHEATS and
// EXIT TO DESKTOP, in the game's font and colours (0x804050, the selected row pulsing through the table at 0x8006079C),
// the box grown to hold them (the quit question's too). Cross on one of them opens its page in the same box: Up/Down,
// Left/Right or Cross to change a value, Triangle or Circle (or BACK) to return. While a page is open the game reads
// neither Start nor Cross.
//
// The front end's OPTIONS menu is the function at offset 0x3FF8 of its code module (delfront), called each frame
// while the front end runs; tools/nsod_lift_modules.py routes it through the dispatcher (port/natives_modules.txt).
// It slides in, takes the pad, slides out towards SCREEN ADJUST, CONTROLS or the title menu. frontOptions() is that
// function, the same steps, with VIDEO, CHEATS and EXIT TO DESKTOP after CONTROLS and the box grown upwards to hold
// seven rows; the pages are the pause menu's.
#include "nsod_menu.h"

#include "bozo/ps1/ps1.h"
#include "bozo/ps1/recomp.h"
#include "bozo/ps1/scene.h"
#include "bozo/state.h"

#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <mutex>

#ifdef NSOD_WINDOW
#include "bozo/app/settings_tabs.h"
#include "imgui.h"
#endif

namespace nsod
{
    namespace
    {
        // NINJA.EXE's globals (gp 0x8006A2B0)
        constexpr uint32_t kLanguage = 0x8006A2B4;   // gp+4
        constexpr uint32_t kCursor = 0x8006BA10;     // gp+5984: the pause menu's row
        constexpr uint32_t kSubmenu = 0x8006BA14;    // gp+5988: 0 the rows, 1 the quit question
        constexpr uint32_t kSfxVolume = 0x8006BA54;  // gp+6052: 0 quiet, 1 medium, 2 loud
        constexpr uint32_t kMusicVolume = 0x8006BA78; // gp+6088
        constexpr uint32_t kSfxLevel = 0x8006B95C;   // gp+5804: the effects' level (from the table at 0x80067884)
        constexpr uint32_t kPulse = 0x8006BAA4;      // gp+6132: the selected row's pulse
        constexpr uint32_t kPad = 0x8006D5E8;        // gp+13112: the buttons held (PS1 order)
        constexpr uint32_t kPadBefore = 0x8006D5F4;  // gp+13124: at the turn before
        constexpr uint32_t kDemo = 0x8006D600;       // gp+13136, gp+13108: the PAUSED title's other form
        constexpr uint32_t kDemoBits = 0x8006D5E4;
        constexpr uint32_t kText = 0x8006D754;       // the menu's own text buffer (the pause's sprintf writes there)
        // The pause's strings: per row a y and a table by language; the volumes' names; the PAUSED titles
        constexpr uint32_t kRows = 0x8006A878, kVolumeNames = 0x80060760, kTitle = 0x800606AC, kTitleDemo = 0x80060698;
        constexpr uint32_t kPulseColours = 0x8006079C, kSfxLevels = 0x80067884;
        // Its functions
        constexpr uint32_t kDrawText = 0x800180A0, kDrawTitle = 0x80051A9C, kRect = 0x80051A28, kSound = 0x80055F54;
        constexpr uint32_t kMenuDraw = 0x8001BE60, kMenuInput = 0x8001BA60, kMenuBox = 0x8001C21C;
        // The player's counters (docs/RECOMP_NOTES.md sections 12 and 17)
        constexpr uint32_t kLives = 0x8006D030, kHealth = 0x8006D09C, kHealthMax = 0x8006D05C;
        constexpr uint32_t kPotions = 0x8006D0A0, kSmoke = 0x8006D07C;
        constexpr uint32_t kMoney = 0x8006D044, kMoneyMost = 999; // the HUD's coins: three digits

        constexpr uint32_t kUp = 0x0010, kRight = 0x0020, kDown = 0x0040, kLeft = 0x0080, kStart = 0x0008;
        constexpr uint32_t kTriangle = 0x1000, kCircle = 0x2000, kCross = 0x4000;
        constexpr uint32_t kNormal = 0x804050, kQuestion = 0x504080;
        constexpr int kGameRows = 4; // RETURN TO GAME, SFX VOLUME, MUSIC VOLUME, QUIT GAME

        // The front end's OPTIONS menu: delfront's variables and functions (offsets from the module's base)
        constexpr uint32_t kFeState = 0xBA34;   // 0 closed, 1 sliding in, 2 open, 3 sliding out, 4 gone
        constexpr uint32_t kFeX = 0xC248;       // the panel's x, 16.16
        constexpr uint32_t kFeSpeed = 0xC258;   // its speed, 16.16
        constexpr uint32_t kFeCursor = 0xB674;  // the row
        constexpr uint32_t kFePad = 0xB0D4;     // the buttons held
        constexpr uint32_t kFeLock = 0xB080;    // Up / Down held since the cursor moved
        constexpr uint32_t kFeCross = 0xB660;   // Cross or Start held: the row acts on its release
        constexpr uint32_t kFeBack = 0xBA24;    // sliding out towards the title menu
        constexpr uint32_t kFeVoice = 0xADB8;   // the effect playing (stopped when the effects' volume changes)
        constexpr uint32_t kFeBox = 0x1B70, kFeControls = 0x5F68;
        // its strings, a table by language each
        constexpr uint32_t kFeTitle = 0xAA5C, kFeScreenAdjust = 0xAC8C, kFeControlsName = 0xACA0;
        constexpr uint32_t kFeSelect = 0xAA70, kFeBackName = 0xAA98, kFeMove = 0xAAD4;
        // NINJA.EXE's: the two volume rows' formats, the music's levels; its functions
        constexpr uint32_t kFeSfxFormat = 0x80060724, kFeMusicFormat = 0x80060738, kMusicLevels = 0x80067878;
        constexpr uint32_t kStopVoice = 0x80056894, kSetMusicLevel = 0x80019CE0, kApplyMusic = 0x80019574;
        constexpr uint32_t kButton = 0x80051C70;
        constexpr uint32_t kFeNormal = 0x606060, kFeTitleColour = 0x323280, kFeHint = 0x206020;
        constexpr uint32_t kActButtons = kCross | kStart | kTriangle | kCircle;
        constexpr int kFeRows = 7;              // SFX, MUSIC, SCREEN ADJUST, CONTROLS, VIDEO, CHEATS, EXIT TO DESKTOP
        constexpr uint32_t kFeFirstY = 0x50;    // the game's four rows start at 0x80: three rows higher
        constexpr uint32_t kFeBoxY = 0x4C, kFeBoxH = 0x98; // the game's: 0x7C, 0x68 (both end at 0xE4)

        std::mutex g_hostMutex;
        MenuHost g_host;
        std::atomic<bool> g_quit{false};
        std::atomic<bool> g_infiniteHealth{false}, g_infiniteLives{false}, g_infiniteItems{false},
            g_infiniteMoney{false};

        enum class Page
        {
            None,
            Video,
            Cheats,
            Exit,
        };
        Page g_page = Page::None;
        int g_row = 0;
        uint32_t g_before = 0; // the buttons at the last turn, unmasked
        uint32_t g_feBefore = 0; // the front end's
        bool g_pageFront = false; // the page open is the front end's
        bool g_feWait = false;   // a page closed with Cross: the OPTIONS rows wait for its release

        // NINJA.EXE is the program running (the boot program has none of its strings)
        bool ninjaRunning() { return rd32(0x8006A53C) == 0x55544552u; } // "RETU"

        // ---- Calls into the game ----
        uint32_t call(Ctx *c, uint32_t fn, std::initializer_list<uint32_t> args)
        {
            c->r[29] -= 32;
            int i = 0;
            for (uint32_t a : args)
            {
                if (i < 4)
                    c->r[4 + i] = a;
                else
                    wr32(c->r[29] + 4u * i, a);
                ++i;
            }
            rt_call(c, fn);
            c->r[29] += 32;
            return c->r[2];
        }
        void putText(const std::string &s)
        {
            const size_t n = std::min<size_t>(s.size(), 140);
            for (size_t k = 0; k < n; ++k)
                wr8(kText + (uint32_t)k, (uint8_t)s[k]);
            wr8(kText + (uint32_t)n, 0);
        }
        std::string guestString(uint32_t at)
        {
            std::string s;
            for (uint32_t k = 0; k < 64; ++k)
            {
                const uint32_t ch = rd8(at + k);
                if (!ch) break;
                s += (char)ch;
            }
            return s;
        }
        std::string upper(std::string s)
        {
            for (char &ch : s)
                if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
            return s;
        }

        // ---- The rows ----
        struct Row
        {
            std::string text;
        };
        std::vector<MenuChoice> videoRows()
        {
            {
                std::lock_guard<std::mutex> lock(g_hostMutex);
                if (g_host.video) return g_host.video();
            }
            return {{"Widescreen", {"Off", "On"}, bozo::ps1::widescreen() ? 1 : 0}};
        }
        void setVideo(int row, int value)
        {
            {
                std::lock_guard<std::mutex> lock(g_hostMutex);
                if (g_host.setVideo)
                {
                    g_host.setVideo(row, value);
                    return;
                }
            }
            if (row == 0) bozo::ps1::setWidescreen(value == 1);
        }
        std::vector<MenuChoice> cheatRows()
        {
            return {{"Infinite health", {"Off", "On"}, g_infiniteHealth.load() ? 1 : 0},
                    {"Infinite lives", {"Off", "On"}, g_infiniteLives.load() ? 1 : 0},
                    {"Infinite items", {"Off", "On"}, g_infiniteItems.load() ? 1 : 0},
                    {"Infinite money", {"Off", "On"}, g_infiniteMoney.load() ? 1 : 0}};
        }
        void setCheat(int row, int value)
        {
            std::atomic<bool> *const flags[4] = {&g_infiniteHealth, &g_infiniteLives, &g_infiniteItems,
                                                 &g_infiniteMoney};
            if (row >= 0 && row < 4) flags[row]->store(value == 1);
        }
        std::vector<MenuChoice> pageChoices()
        {
            if (g_page == Page::Video) return videoRows();
            if (g_page == Page::Cheats) return cheatRows();
            return {};
        }
        std::vector<std::string> pageRows();
        // The text of each row shown (the game's form: "NAME (VALUE)")
        std::vector<std::string> shownRows()
        {
            std::vector<std::string> rows;
            const uint32_t language = rd32(kLanguage);
            if (g_page == Page::None)
            {
                for (int r = 0; r < kGameRows; ++r)
                {
                    const std::string format = guestString(rd32(rd32(kRows + 8u * r + 4u) + 4u * language));
                    std::string text = format;
                    const size_t at = format.find("%s");
                    if (at != std::string::npos)
                    {
                        const uint32_t volume = rd32(r == 1 ? kSfxVolume : kMusicVolume);
                        text = format.substr(0, at) + guestString(rd32(kVolumeNames + 4u * (language * 3u + volume))) +
                               format.substr(at + 2);
                    }
                    rows.push_back(text);
                }
                rows.push_back("VIDEO");
                rows.push_back("CHEATS");
                rows.push_back("EXIT TO DESKTOP");
                return rows;
            }
            return pageRows();
        }
        // A page's rows: its choices, then BACK; or the exit question, YES and NO
        std::vector<std::string> pageRows()
        {
            std::vector<std::string> rows;
            if (g_page == Page::Exit)
            {
                rows.push_back("EXIT TO DESKTOP?");
                rows.push_back("YES");
                rows.push_back("NO");
                return rows;
            }
            for (const MenuChoice &m : pageChoices())
            {
                const std::string value = m.current >= 0 && m.current < (int)m.values.size() ? m.values[m.current] : "";
                rows.push_back(upper(m.name) + " (" + upper(value) + ")");
            }
            rows.push_back("BACK");
            return rows;
        }

        // ---- A page open (VIDEO, CHEATS, EXIT TO DESKTOP), in the pause or the front end ----
        struct Sounds
        {
            uint32_t move, change, back;
        };
        // One turn of a page: Up/Down move, Left/Right or Cross change, Triangle, Circle or BACK return (on a button's
        // press, `before` the buttons at the turn before). Returns whether the page closed.
        bool pageInput(Ctx *c, uint32_t held, uint32_t before, Sounds sound)
        {
            auto fresh = [&](uint32_t b) { return (held & b) && !(before & b); };
            const std::vector<MenuChoice> choices = pageChoices();
            const int first = g_page == Page::Exit ? 1 : 0;
            const int last = g_page == Page::Exit ? 2 : (int)choices.size();
            if (fresh(kDown) && g_row < last) ++g_row, call(c, kSound, {sound.move});
            if (fresh(kUp) && g_row > first) --g_row, call(c, kSound, {sound.move});
            bool close = fresh(kTriangle) || fresh(kCircle);
            if (g_page == Page::Exit)
            {
                if (fresh(kCross))
                {
                    if (g_row == 1) g_quit.store(true);
                    close = true;
                }
            }
            else if (g_row == (int)choices.size())
                close = close || fresh(kCross);
            else
            {
                const MenuChoice &m = choices[g_row];
                const int n = (int)m.values.size();
                int v = m.current;
                if (fresh(kLeft)) v = v > 0 ? v - 1 : v;
                if (fresh(kRight)) v = v < n - 1 ? v + 1 : v;
                if (fresh(kCross)) v = (v + 1) % (n > 0 ? n : 1);
                if (v != m.current && n > 0)
                {
                    if (g_page == Page::Video)
                        setVideo(g_row, v);
                    else
                        setCheat(g_row, v);
                    call(c, kSound, {sound.change});
                }
            }
            if (close)
            {
                g_page = Page::None;
                call(c, kSound, {sound.back});
            }
            return close;
        }
        // A page belongs to the menu that opened it: the pause's or the front end's
        void claimPage(bool front)
        {
            if (g_page != Page::None && g_pageFront != front) g_page = Page::None;
        }
        void openPage(int row, bool front) // row 0 VIDEO, 1 CHEATS, 2 EXIT TO DESKTOP
        {
            g_pageFront = front;
            g_page = row == 0 ? Page::Video : row == 1 ? Page::Cheats : Page::Exit;
            g_row = g_page == Page::Exit ? 2 : 0; // NO, as the game's question
        }

        // The selected row's colour: the pulse one step on (the game's way, in both menus)
        uint32_t pulseColour()
        {
            uint32_t pulse = rd32(kPulse) + 1;
            uint32_t step = pulse >> 1;
            if (step >= 8) pulse = 1, step = 0;
            wr32(kPulse, pulse);
            return rd32(kPulseColours + 4u * step) & 0xFFFFFF;
        }

        // ---- 0x8001C21C: the box, as tall as the port's longest list of rows (the paused picture under it is not
        // redrawn, so a shorter box would leave the rows of a longer one showing) ----
        constexpr int kBoxRows = kGameRows + 3;
        void drawBox(Ctx *c)
        {
            const uint32_t fill = 0x201008, edge = 0x403018;
            const uint32_t h = 8u * (uint32_t)kBoxRows + 8u; // four rows: 40, as the game's
            call(c, kRect, {64, 100, 192, h, fill});
            call(c, kRect, {63, 99, 193, 1, edge});
            call(c, kRect, {63, 100 + h, 193, 1, edge});
            call(c, kRect, {63, 99, 1, h + 1, edge});
            call(c, kRect, {256, 99, 1, h + 1, edge});
            // the title's panel, as the game draws it for each language
            if (rd32(kLanguage) == 1)
            {
                call(c, kRect, {32, 36, 256, 32, fill});
                call(c, kRect, {31, 35, 257, 1, edge});
                call(c, kRect, {31, 68, 257, 1, edge});
                call(c, kRect, {31, 35, 1, 33, edge});
                call(c, kRect, {288, 35, 1, 33, edge});
            }
            else
            {
                call(c, kRect, {68, 36, 184, 32, fill});
                call(c, kRect, {67, 35, 185, 1, edge});
                call(c, kRect, {67, 68, 185, 1, edge});
                call(c, kRect, {67, 35, 1, 33, edge});
                call(c, kRect, {252, 35, 1, 33, edge});
            }
        }

        // 0x8001C21C (also the quit question's box, 0x8001BC40)
        void menuBox(Ctx *c)
        {
            uint32_t regs[32];
            std::memcpy(regs, c->r, sizeof regs);
            const uint32_t hi = c->hi, lo = c->lo;
            drawBox(c);
            std::memcpy(c->r, regs, sizeof regs);
            c->hi = hi;
            c->lo = lo;
        }

        // 0x8001BE60: the pause menu's picture
        void menuDraw(Ctx *c)
        {
            uint32_t regs[32];
            std::memcpy(regs, c->r, sizeof regs);
            const uint32_t hi = c->hi, lo = c->lo;

            claimPage(false);
            const uint32_t lit = pulseColour();
            const std::vector<std::string> rows = shownRows();
            const int selected = g_page == Page::None ? (int)rd32(kCursor) : g_row;
            for (size_t r = 0; r < rows.size(); ++r)
            {
                putText(rows[r]);
                uint32_t y = 0x68u + 8u * (uint32_t)r, colour = (int)r == selected ? lit : kNormal;
                if (g_page == Page::Exit) // as the game's quit question (0x8001BC40): its question, then YES and NO
                    y = r == 0 ? 106u : 110u + 8u * (uint32_t)r, colour = r == 0 ? kQuestion : colour;
                call(c, kDrawText, {kText, 160, y, colour, 0x10100});
            }
            const uint32_t language = rd32(kLanguage);
            if (rd32(kDemo) != 0)
            {
                if (rd32(kDemoBits) & 4) call(c, kDrawTitle, {rd32(kTitleDemo + 4u * language), 160, 44, 0xFF8080, 0x10100});
            }
            else
                call(c, kDrawTitle, {rd32(kTitle + 4u * language), 160, 44, 0xFF8080, 0x10100});
            drawBox(c);

            std::memcpy(c->r, regs, sizeof regs);
            c->hi = hi;
            c->lo = lo;
        }

        // 0x8001BA60(last row): the cursor and the volumes, as the game's; then the port's rows and pages
        void menuInput(Ctx *c)
        {
            uint32_t regs[32];
            std::memcpy(regs, c->r, sizeof regs);
            const uint32_t hi = c->hi, lo = c->lo;
            const uint32_t held = rd32(kPad), before = rd32(kPadBefore);
            auto pressed = [&](uint32_t b) { return (held & b) && !(before & b); };
            auto fresh = [&](uint32_t b) { return (held & b) && !(g_before & b); }; // the port's own edge
            claimPage(false);

            if (g_page == Page::None)
            {
                int last = (int)c->r[4];
                const bool rows = rd32(kSubmenu) == 0;
                if (rows && last == kGameRows - 1) last = kGameRows + 2;
                int cursor = (int)rd32(kCursor);
                if (pressed(kDown) && cursor < last) wr32(kCursor, (uint32_t)++cursor), call(c, kSound, {38});
                if (pressed(kUp) && cursor > 0) wr32(kCursor, (uint32_t)--cursor), call(c, kSound, {38});
                const int step = pressed(kLeft) ? -1 : pressed(kRight) ? 1 : 0;
                if (rows && (cursor == 1 || cursor == 2))
                {
                    const uint32_t at = cursor == 1 ? kSfxVolume : kMusicVolume;
                    const int old = (int)rd32(at);
                    int v = old + step;
                    if (v < 0) v = 0;
                    if (v > 2) v = 2;
                    wr32(at, (uint32_t)v);
                    if (v != old)
                    {
                        if (cursor == 1) wr32(kSfxLevel, rd32(kSfxLevels + 4u * (uint32_t)v));
                        call(c, kSound, {2});
                    }
                }
                if (rows && cursor >= kGameRows && fresh(kCross))
                {
                    openPage(cursor - kGameRows, false);
                    call(c, kSound, {2});
                }
            }
            else
            {
                pageInput(c, held, g_before, {38, 2, 38});
                wr32(kPad, held & ~(kStart | kCross)); // the pause stays, its own rows untouched
            }
            g_before = held;

            std::memcpy(c->r, regs, sizeof regs);
            c->hi = hi;
            c->lo = lo;
        }

        // ---- delfront + 0x3FF8: the front end's OPTIONS menu, one frame ----
        // The hints under the box, as the game draws them for each language: its buttons (Cross, Triangle, Up, Down)
        // and SELECT, BACK, MOVE, x from the panel's; three languages in the small font
        struct Hints
        {
            int16_t button[4];
            int16_t text[3];
            bool small;
        };
        constexpr Hints kHints[5] = {{{0x14, 0x86, 0xE2, 0xEE}, {0x24, 0x96, 0xFE}, false},
                                     {{0x14, 0x7C, 0xD8, 0xE4}, {0x24, 0x8C, 0xF4}, false},
                                     {{0x14, 0x7C, 0xE4, 0xF0}, {0x24, 0x8C, 0x100}, true},
                                     {{0x14, 0x74, 0xC8, 0xD4}, {0x24, 0x84, 0xE4}, true},
                                     {{0x14, 0x72, 0xD4, 0xDF}, {0x24, 0x82, 0xF0}, true}};

        std::string volumeRow(uint32_t formats, uint32_t volumeAt, uint32_t language)
        {
            const std::string format = guestString(rd32(formats + 4u * language));
            const size_t at = format.find("%s");
            if (at == std::string::npos) return format;
            return format.substr(0, at) + guestString(rd32(kVolumeNames + 4u * (language * 3u + rd32(volumeAt)))) +
                   format.substr(at + 2);
        }

        void frontOptions(Ctx *c)
        {
            uint32_t regs[32];
            std::memcpy(regs, c->r, sizeof regs);
            const uint32_t hi = c->hi, lo = c->lo;
            const uint32_t mb = bozo::ps1::moduleBase("delfront");
            const uint32_t held = mb ? rd32(mb + kFePad) : 0;
            const uint32_t lit = pulseColour();
            const int32_t state = mb ? (int32_t)rd32(mb + kFeState) : 0;
            if (state > 0)
            {
                claimPage(true);
                // the panel sliding in from the right, or out to the left
                if (state == 1)
                {
                    g_page = Page::None;
                    g_feWait = false;
                    const int32_t x = (int32_t)rd32(mb + kFeX) + (int32_t)rd32(mb + kFeSpeed);
                    const int32_t speed = std::min<int32_t>((int32_t)rd32(mb + kFeSpeed) + 0x18000, -0x40000);
                    wr32(mb + kFeSpeed, (uint32_t)speed);
                    wr32(mb + kFeX, (uint32_t)x);
                    if (x < 0) wr32(mb + kFeX, 0), wr32(mb + kFeState, 2);
                }
                if (rd32(mb + kFeState) == 3)
                {
                    const int32_t x = (int32_t)rd32(mb + kFeX) + (int32_t)rd32(mb + kFeSpeed);
                    wr32(mb + kFeSpeed, rd32(mb + kFeSpeed) - 0x18000);
                    wr32(mb + kFeX, (uint32_t)x);
                    if (x < -0x1400000) // out of sight: on to the title menu, SCREEN ADJUST or CONTROLS
                    {
                        wr32(mb + kFeX, (uint32_t)-0x1400000);
                        wr32(mb + kFeState, 4);
                        const uint32_t row = rd32(mb + kFeCursor);
                        if (rd32(mb + kFeBack))
                        {
                            wr32(mb + 0xB0A0, 0x1400000), wr32(mb + 0xB084, 1), wr32(mb + 0xB0CC, 0xFFE20000);
                            wr32(mb + kFeBack, 0);
                        }
                        else if (row == 2)
                            wr32(mb + 0xC244, 0x1400000), wr32(mb + 0xBA2C, 1), wr32(mb + 0xC250, 0xFFE20000);
                        else if (row == 3)
                        {
                            wr32(mb + 0xC254, 0x1400000), wr32(mb + 0xC240, 1), wr32(mb + 0xC260, 0xFFE20000);
                            wr32(mb + 0xB678, 0);
                            call(c, mb + kFeControls, {});
                        }
                    }
                }

                // the picture: the title's panel and OPTIONS, the box, the rows, the hints
                const uint32_t x = (uint32_t)(int32_t)(int16_t)(rd32(mb + kFeX) >> 16);
                const uint32_t language = rd32(kLanguage);
                call(c, mb + kFeBox, {x + 0x68, 0x10, 0x70, 0x18});
                call(c, kDrawTitle, {rd32(mb + kFeTitle + 4u * language), x + 0xA0, 0x14, kFeTitleColour, 0x10100});
                call(c, mb + kFeBox, {x + 0x10, kFeBoxY, 0x120, kFeBoxH});
                std::vector<std::string> rows;
                int selected = g_row;
                if (g_page == Page::None)
                {
                    rows = {volumeRow(kFeSfxFormat, kSfxVolume, language), volumeRow(kFeMusicFormat, kMusicVolume, language),
                            guestString(rd32(mb + kFeScreenAdjust + 4u * language)),
                            guestString(rd32(mb + kFeControlsName + 4u * language)), "VIDEO", "CHEATS", "EXIT TO DESKTOP"};
                    selected = (int)rd32(mb + kFeCursor);
                }
                else
                    rows = pageRows();
                for (size_t r = 0; r < rows.size(); ++r)
                {
                    putText(rows[r]);
                    const uint32_t colour = g_page == Page::Exit && r == 0 ? kFeTitleColour : (int)r == selected ? lit : kFeNormal;
                    call(c, kDrawTitle, {kText, x + 0xA0, kFeFirstY + 0x10u * (uint32_t)r, colour, 0x10100});
                }
                const Hints &h = kHints[language < 5 ? language : 0];
                const uint32_t buttons[4] = {0, 3, 8, 9}, names[3] = {kFeSelect, kFeBackName, kFeMove};
                for (int k = 0; k < 4; ++k)
                    call(c, kButton, {x + (uint32_t)h.button[k], 0xD1, buttons[k]});
                for (int k = 0; k < 3; ++k)
                    call(c, h.small ? kDrawText : kDrawTitle,
                         {rd32(mb + names[k] + 4u * language), x + (uint32_t)h.text[k], h.small ? 0xD4u : 0xD0u, kFeHint, 0x100});

                // the pad, once the panel is in place
                if (rd32(mb + kFeX) == 0 && rd32(mb + kFeState) == 2)
                {
                    if (g_page != Page::None)
                    {
                        if (pageInput(c, held, g_feBefore, {0x40, 0x41, 0x3F})) g_feWait = (held & kActButtons) != 0;
                    }
                    else
                    {
                        // Cross or Start: the row acts when it is let go (as the game's). After a page, the button
                        // that closed it acts once it has been let go.
                        if (g_feWait) g_feWait = (held & kActButtons) != 0;
                        if (!g_feWait && (held & (kCross | kStart)))
                            wr32(mb + kFeCross, 1);
                        else if (!g_feWait && rd32(mb + kFeCross) == 1)
                        {
                            wr32(mb + kFeCross, 0);
                            const uint32_t row = rd32(mb + kFeCursor);
                            if (row == 0)
                            {
                                const uint32_t v = (rd32(kSfxVolume) + 1) % 3;
                                const uint32_t voice = rd32(mb + kFeVoice);
                                wr32(kSfxVolume, v);
                                wr32(kSfxLevel, rd32(kSfxLevels + 4u * v));
                                call(c, kStopVoice, {voice});
                                wr32(mb + kFeVoice, 0xFFFFFFFF);
                            }
                            else if (row == 1)
                            {
                                const uint32_t v = (rd32(kMusicVolume) + 1) % 3;
                                wr32(kMusicVolume, v);
                                call(c, kSetMusicLevel, {rd32(kMusicLevels + 4u * v)});
                                call(c, kApplyMusic, {});
                            }
                            else if (row == 2 || row == 3)
                                wr32(mb + kFeSpeed, 0xFFFC0000), wr32(mb + kFeState, 3);
                            else
                                openPage((int)row - 4, true);
                            call(c, kSound, {0x41});
                        }
                        if (!g_feWait && (held & kTriangle)) // back to the title menu
                        {
                            wr32(mb + kFeSpeed, 0xFFFC0000), wr32(mb + kFeState, 3), wr32(mb + kFeBack, 1);
                            call(c, kSound, {0x3F});
                        }
                        if (!(held & (kUp | kDown))) wr32(mb + kFeLock, 0);
                        if (rd32(mb + kFeLock) == 0)
                        {
                            int row = (int)rd32(mb + kFeCursor);
                            if (held & kUp)
                            {
                                wr32(mb + kFeLock, 1);
                                if (--row < 0) row = 0;
                                else call(c, kSound, {0x40});
                                wr32(mb + kFeCursor, (uint32_t)row);
                            }
                            if (held & kDown)
                            {
                                wr32(mb + kFeLock, 1);
                                if (++row >= kFeRows) row = kFeRows - 1;
                                else call(c, kSound, {0x40});
                                wr32(mb + kFeCursor, (uint32_t)row);
                            }
                        }
                    }
                }
            }
            g_feBefore = held;
            std::memcpy(c->r, regs, sizeof regs);
            c->hi = hi;
            c->lo = lo;
        }
    }

    void setMenuHost(MenuHost host)
    {
        std::lock_guard<std::mutex> lock(g_hostMutex);
        g_host = std::move(host);
    }

    void bindMenu()
    {
        g_page = Page::None;
        bozo::ps1::bind(kMenuDraw, menuDraw, "PauseMenuDraw");
        bozo::ps1::bind(kMenuInput, menuInput, "PauseMenuInput");
        bozo::ps1::bind(kMenuBox, menuBox, "PauseMenuBox");
        bozo::ps1::bindModule("delfront", 0x3FF8, frontOptions, "FrontOptions");
    }

    void menuVBlank()
    {
        if (!ninjaRunning()) return;
        if (g_infiniteHealth.load())
        {
            const uint32_t health = rd32(kHealth), most = rd32(kHealthMax);
            if ((int32_t)health > 0 && (int32_t)most > 0 && health < most) wr32(kHealth, most);
        }
        if (g_infiniteLives.load() && rd32(kLives) < 9) wr32(kLives, 9);
        if (g_infiniteItems.load())
        {
            if (rd32(kPotions) < 9) wr32(kPotions, 9);
            if (rd32(kSmoke) < 9) wr32(kSmoke, 9);
        }
        if (g_infiniteMoney.load() && rd32(kMoney) < kMoneyMost) wr32(kMoney, kMoneyMost);
    }

    std::atomic<bool> &quitRequested() { return g_quit; }

    void serializeMenu(bozo::state::Archive &a)
    {
        int page = static_cast<int>(g_page);
        bozo::state::fields(a, page, g_row, g_before, g_feBefore, g_pageFront, g_feWait);
        g_page = static_cast<Page>(page);
    }

    void registerTabs()
    {
#ifdef NSOD_WINDOW
        bozo::app::ui::registerTab("Cheats", [] {
            ImGui::TextDisabled("They act in a level, at once. Also in the game's pause menu (Start, then CHEATS).");
            std::atomic<bool> *const flags[4] = {&g_infiniteHealth, &g_infiniteLives, &g_infiniteItems,
                                                 &g_infiniteMoney};
            const char *const names[4] = {"Infinite health", "Infinite lives (held at 9)",
                                          "Infinite items (potions and smoke bombs held at 9)",
                                          "Infinite money (coins held at 999)"};
            for (int k = 0; k < 4; ++k)
            {
                bool on = flags[k]->load();
                if (ImGui::Checkbox(names[k], &on)) flags[k]->store(on);
            }
        });
        bozo::app::ui::registerTab("Game", [] {
            static bool asking = false;
            ImGui::TextDisabled("Also in the game's pause menu (Start, then EXIT TO DESKTOP).");
            if (!asking)
            {
                if (ImGui::Button("Exit to desktop")) asking = true;
            }
            else
            {
                ImGui::TextUnformatted("Exit the game? Progress since the last save is lost.");
                if (ImGui::Button("Exit")) g_quit.store(true);
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) asking = false;
            }
        });
#endif
    }
}
