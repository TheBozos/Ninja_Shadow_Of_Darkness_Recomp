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
#include "nsod_menu.h"

#include "bozo/ps1/ps1.h"
#include "bozo/ps1/recomp.h"
#include "bozo/ps1/scene.h"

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
        // The player's counters (docs/RECOMP_NOTES.md section 12)
        constexpr uint32_t kLives = 0x8006D030, kHealth = 0x8006D09C, kHealthMax = 0x8006D05C;
        constexpr uint32_t kPotions = 0x8006D0A0, kSmoke = 0x8006D07C;

        constexpr uint32_t kUp = 0x0010, kRight = 0x0020, kDown = 0x0040, kLeft = 0x0080, kStart = 0x0008;
        constexpr uint32_t kTriangle = 0x1000, kCircle = 0x2000, kCross = 0x4000;
        constexpr uint32_t kNormal = 0x804050, kQuestion = 0x504080;
        constexpr int kGameRows = 4; // RETURN TO GAME, SFX VOLUME, MUSIC VOLUME, QUIT GAME

        std::mutex g_hostMutex;
        MenuHost g_host;
        std::atomic<bool> g_quit{false};
        std::atomic<bool> g_infiniteHealth{false}, g_infiniteLives{false}, g_infiniteItems{false};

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
                    {"Infinite items", {"Off", "On"}, g_infiniteItems.load() ? 1 : 0}};
        }
        void setCheat(int row, int value)
        {
            std::atomic<bool> *const flags[3] = {&g_infiniteHealth, &g_infiniteLives, &g_infiniteItems};
            if (row >= 0 && row < 3) flags[row]->store(value == 1);
        }
        std::vector<MenuChoice> pageChoices()
        {
            if (g_page == Page::Video) return videoRows();
            if (g_page == Page::Cheats) return cheatRows();
            return {};
        }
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

            uint32_t pulse = rd32(kPulse) + 1;
            uint32_t step = pulse >> 1;
            if (step >= 8) pulse = 1, step = 0;
            wr32(kPulse, pulse);
            const uint32_t lit = rd32(kPulseColours + 4u * step) & 0xFFFFFF;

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
                    g_page = cursor == kGameRows ? Page::Video : cursor == kGameRows + 1 ? Page::Cheats : Page::Exit;
                    g_row = g_page == Page::Exit ? 2 : 0; // NO, as the game's question
                    call(c, kSound, {2});
                }
            }
            else
            {
                const std::vector<MenuChoice> choices = pageChoices();
                const int first = g_page == Page::Exit ? 1 : 0;
                const int last = g_page == Page::Exit ? 2 : (int)choices.size();
                if (fresh(kDown) && g_row < last) ++g_row, call(c, kSound, {38});
                if (fresh(kUp) && g_row > first) --g_row, call(c, kSound, {38});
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
                        call(c, kSound, {2});
                    }
                }
                if (close)
                {
                    g_page = Page::None;
                    call(c, kSound, {38});
                }
                wr32(kPad, held & ~(kStart | kCross)); // the pause stays, its own rows untouched
            }
            g_before = held;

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
    }

    std::atomic<bool> &quitRequested() { return g_quit; }

    void registerTabs()
    {
#ifdef NSOD_WINDOW
        bozo::app::ui::registerTab("Cheats", [] {
            ImGui::TextDisabled("They act in a level, at once. Also in the game's pause menu (Start, then CHEATS).");
            std::atomic<bool> *const flags[3] = {&g_infiniteHealth, &g_infiniteLives, &g_infiniteItems};
            const char *const names[3] = {"Infinite health", "Infinite lives (held at 9)", "Infinite items (potions and smoke bombs held at 9)"};
            for (int k = 0; k < 3; ++k)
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
