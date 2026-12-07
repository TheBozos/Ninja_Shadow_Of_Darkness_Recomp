// The port's own options in the game's pause menu and the front end's OPTIONS menu, drawn by the game's own text and
// box functions (port/nsod_menu.cpp, docs/RECOMP_NOTES.md section 12), its cheats, and the settings window's Cheats
// and Game tabs (F2).
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace bozo::state
{
    class Archive;
}

namespace nsod
{
    // A setting the Video page shows: its name, its values, the current one.
    struct MenuChoice
    {
        std::string name;
        std::vector<std::string> values;
        int current = 0;
    };
    // What the window's build gives the menu (nsod_main.cpp): the video settings. Without it the Video page has
    // widescreen alone.
    struct MenuHost
    {
        std::function<std::vector<MenuChoice>()> video;
        std::function<void(int row, int value)> setVideo;
    };
    void setMenuHost(MenuHost host);

    // Binds the pause menu's functions (port/natives.txt) and the front end's OPTIONS menu (port/natives_modules.txt)
    // to the port's: call from NINJA.EXE's bind.
    void bindMenu();
    // At each VBlank (the game thread): the cheats that are on.
    void menuVBlank();
    // Set by Exit to desktop (the pause menu, the Game tab): the run ends at the next VBlank (Options::stop).
    std::atomic<bool> &quitRequested();
    // The settings window's Cheats and Game tabs (the window's build).
    void registerTabs();
    // Save states: the port's pages (the one open, its row, the buttons it last saw). The cheats are the player's
    // settings, not the game's state: a load keeps them.
    void serializeMenu(bozo::state::Archive &a);
}
