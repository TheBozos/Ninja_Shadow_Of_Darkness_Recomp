// Ninja: Shadow of Darkness (SLUS-00435) on BozoEngine's PS1 target (docs/ps1-target.md in BozoEngine).
//
// The disc's two programs are lifted from the player's disc at build time (tools/build_port.sh, into a scratch folder:
// never into this repository): SLUS_004.35, the boot program that plays the two movies and starts NINJA.EXE, and
// NINJA.EXE with its level modules. This file binds each program's library functions to the engine's natives (the
// same addresses as port/natives_boot.txt and port/natives.txt, which the lifts route through the dispatcher) and
// runs the disc from its boot program, headless or in the window.
//
//   nsod <game .cue> [--window] [--hidden] [--mute] [--soft-picture] [--widescreen] [--no-intro] [--out DIR] [--frames N]
//        [--wav FILE] [--memcard FILE | --no-memcard] [--save-at N FILE] [--load-state FILE]
//     --window   in BozoEngine's window (built with NSOD_WINDOW); otherwise headless
//     --no-intro NINJA.EXE at once (no boot program, no movies): the regression tests' start
//     --hidden   the window never shown (a test run)
//     --out DIR  the log and per-frame records (a scratch folder)
//     --frames N stop after N VBlanks
//     --capture DIR F1,F2...  (window) save the picture presented after those VBlanks as PNG in DIR (scratch)
//     --mute     (window) no sound device: the sound is still mixed (the game reads its voices back)
//     --soft-picture  (window) show the soft backend's 1x picture instead of drawing at the window's resolution
//     --widescreen    (window) 16:9 from the start (otherwise the player's video.ini; the Video tab switches it)
//     --wav FILE the sound into a WAV file (44.1 kHz stereo; a scratch file)
//     --memcard FILE  the memory card in slot 1: a raw 128 KiB card image, as emulators keep them (created at the first
//                save). Default: none headless or hidden (the tests), memcard1.mcd beside video.ini in a shown window.
//     --no-memcard    no memory card, also in a shown window
//     --save-at N FILE  a save state into FILE at the first VSync from VBlank N on (a scratch file; the tests')
//     --load-state FILE the run starts from that save state (F7's, or --save-at's)
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <string>
#include <vector>

#include "bozo/audio/wav.h"
#include "bozo/ps1/ps1.h"
#include "bozo/state.h"
#include "nsod_menu.h"
#ifdef NSOD_WINDOW
#include "bozo/app/app.h"
#include "bozo/app/video_settings.h"
#include "bozo/ps1/scene.h"
#include "bozo/ps1/window.h"
#endif

extern const FuncEntry game_table[];
extern const unsigned game_table_size;
extern const uint32_t game_routed[];
extern const unsigned game_routed_size;
extern const FuncEntry boot_table[];
extern const unsigned boot_table_size;
extern const uint32_t boot_routed[];
extern const unsigned boot_routed_size;

namespace
{
    std::string defaultMemcard()
    {
#ifdef NSOD_WINDOW
        const std::filesystem::path &dir = bozo::app::userDirectory();
        if (!dir.empty()) return (dir / "memcard1.mcd").string();
#endif
        return "memcard1.mcd";
    }

    // SLUS_004.35 (port/natives_boot.txt)
    void bindBoot()
    {
        using namespace bozo::ps1;
        bind(0x80012560, native::VSync, "VSync");
        bind(0x8001343c, native::StartPAD, "StartPAD");
        bind(0x8001346c, native::StopPAD, "StopPAD");
        bind(0x800172c4, native::CdInit, "CdInit");
        bind(0x800175a0, native::CdControl, "CdControl");
        bind(0x800176d8, native::CdControlF, "CdControlF");
        bind(0x80017804, native::CdControlB, "CdControlB");
        bind(0x80017530, native::CdSync, "CdSync");
        bind(0x80017550, native::CdReady, "CdReady");
        bind(0x80017588, native::CdReadyCallback, "CdReadyCallback");
        bind(0x80017948, native::CdMix, "CdMix");
        bind(0x80019348, native::CdSearchFile, "CdSearchFile");
        bind(0x80017294, native::StSetRing, "StSetRing");
        bind(0x8001a7d8, native::StSetStream, "StSetStream");
        bind(0x8001a550, native::CdRead2, "CdRead2");
        bind(0x8001a954, native::StGetNext, "StGetNext");
        bind(0x8001a860, native::StFreeRing, "StFreeRing");
        bind(0x8001a664, native::StUnSetRing, "StUnSetRing");
        bind(0x8001aa38, native::StCdInterrupt, "StCdInterrupt");
        bind(0x8001b8ac, native::MdecReset, "MdecReset");
        bind(0x8001b9a8, native::MdecIn, "MdecIn");
        bind(0x8001ba3c, native::MdecOut, "MdecOut");
        bind(0x8001bacc, native::MdecSync, "MdecInSync");
        bind(0x8001bb64, native::MdecSync, "MdecOutSync");
        bind(0x8001bbfc, native::MdecStatus, "MdecStatus");
        // libgpu's driver table (0x80020ed4)
        bind(0x8001676c, native::GpuQueue, "GpuQueue");
        bind(0x80015f24, native::GpuClear, "GpuClear");
        bind(0x80016640, native::GpuControl, "GpuControl");
        bind(0x8001667c, native::GpuPacket, "GpuPacket");
        bind(0x800166cc, native::GpuDrawList, "GpuDrawList");
        bind(0x800163bc, native::GpuStoreImage, "GpuStoreImage");
        bind(0x80016180, native::GpuLoadImage, "GpuLoadImage");
        bind(0x80016a4c, native::GpuRunQueue, "GpuRunQueue");
        bind(0x80016668, native::GpuControlRead, "GpuControlRead");
        bind(0x80015e3c, native::GpuClearList, "GpuClearList");
        bind(0x80016718, native::GpuInfo, "GpuInfo");
        bind(0x80016d38, native::GpuReset, "GpuReset");
        bind(0x80015e24, native::GpuStatus, "GpuStatus");
        bind(0x80016e94, native::GpuSync, "GpuSync");
    }

    // NINJA.EXE (port/natives.txt)
    void bindNatives()
    {
        using namespace bozo::ps1;
        bind(0x8005b100, native::CdInit, "CdInit");
        bind(0x8005c6dc, native::CdControl, "CdControl");
        bind(0x8005c478, native::CdControlF, "CdControlF");
        bind(0x8005c418, native::CdSync, "CdSync");
        bind(0x8005c438, native::CdReady, "CdReady");
        bind(0x8005bac8, native::CdRead, "CdRead");
        bind(0x8005bbd8, native::CdReadSync, "CdReadSync");
        bind(0x8005c468, native::CdReadyCallback, "CdReadyCallback");
        bind(0x8005b2ac, native::StartPAD, "StartPAD");
        bind(0x8005ada4, native::VSync, "VSync");
        // libgpu's driver table (0x800684a8): libgpu's public functions stay lifted, what they ask of the GPU is native
        bind(0x800594cc, native::GpuQueue, "GpuQueue");
        bind(0x800593a8, native::GpuControl, "GpuControl");
        bind(0x800593cc, native::GpuControlRead, "GpuControlRead");
        bind(0x800593e4, native::GpuPacket, "GpuPacket");
        bind(0x8005942c, native::GpuDrawList, "GpuDrawList");
        bind(0x80059140, native::GpuStoreImage, "GpuStoreImage");
        bind(0x80058f10, native::GpuLoadImage, "GpuLoadImage");
        bind(0x80058c08, native::GpuClearList, "GpuClearList");
        bind(0x80059478, native::GpuInfo, "GpuInfo");
        bind(0x80059a68, native::GpuReset, "GpuReset");
        bind(0x80059bb4, native::GpuSync, "GpuSync");
        bind(0x800597a8, native::GpuRunQueue, "GpuRunQueue");
        bind(0x80058bf0, native::GpuStatus, "GpuStatus");
        bind(0x80058cec, native::GpuClear, "GpuClear");
        // libspu: the functions that reach the sound processor (docs/RECOMP_NOTES.md section 8)
        bind(0x8005f100, native::SpuInitHardware, "SpuInitHardware");
        bind(0x8005f364, native::SpuWriteByIo, "SpuWriteByIo");
        bind(0x8005f59c, native::SpuTransfer, "SpuTransfer");
        bind(0x8005f4e4, native::SpuTransferEnd, "SpuTransferEnd");
        bind(0x8005f8ac, native::SpuSetRegister, "SpuSetRegister");
        bind(0x8005f8f8, native::SpuSetRegisterAddress, "SpuSetRegisterAddress");
        bind(0x8005ff50, native::SpuSetVoiceAttrRange, "SpuSetVoiceAttrRange");
        bind(0x8005cc84, native::SpuSetKey, "SpuSetKey");
        bind(0x8005ca4c, native::SpuGetKeyStatus, "SpuGetKeyStatus");
        bind(0x8005d0dc, native::SpuGetAllKeysStatus, "SpuGetAllKeysStatus");
        bind(0x8005d220, native::SpuSetVoiceVolume, "SpuSetVoiceVolume");
        bind(0x8005cc1c, native::SpuSetVoicePitch, "SpuSetVoicePitch");
        bind(0x8005d164, native::SpuSetMasterVolume, "SpuSetMasterVolume");
        // the pause menu with the port's rows (port/nsod_menu.cpp)
        nsod::bindMenu();
    }
}

int main(int argc, char **argv)
{
    bozo::ps1::Options options;
    options.stack = 0x801FFFF0u; // SYSTEM.CNF's STACK
    static bozo::ps1::LibspuData gameLibspu, noLibspu;
    gameLibspu.transferAddress = 0x80069af4u;
    gameLibspu.transferCallback = 0x80069b14u;
    gameLibspu.sampleNotes = 0x80069b74u;
    bool window = false, hidden = false, mute = false, softPicture = false, intro = true, widescreen = false;
    std::string captureDir, captureFrames, wavPath, memcard, saveStatePath;
    bool noMemcard = false;
    uint64_t saveAt = 0;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--window") window = true;
        else if (a == "--hidden") hidden = true;
        else if (a == "--mute") mute = true;
        else if (a == "--soft-picture") softPicture = true;
        else if (a == "--no-intro") intro = false;
        else if (a == "--widescreen") widescreen = true;
        else if (a == "--wav" && i + 1 < argc) wavPath = argv[++i];
        else if (a == "--memcard" && i + 1 < argc) memcard = argv[++i];
        else if (a == "--no-memcard") noMemcard = true;
        else if (a == "--save-at" && i + 2 < argc)
        {
            saveAt = std::strtoull(argv[++i], nullptr, 10);
            saveStatePath = argv[++i];
        }
        else if (a == "--load-state" && i + 1 < argc) options.loadState = argv[++i];
        else if (a == "--out" && i + 1 < argc) options.outDir = argv[++i];
        else if (a == "--frames" && i + 1 < argc) options.frameLimit = (uint32_t)std::strtoul(argv[++i], nullptr, 10);
        else if (a == "--capture" && i + 2 < argc)
        {
            captureDir = argv[++i];
            captureFrames = argv[++i];
        }
        else if (options.cue.empty() && a[0] != '-') options.cue = a;
        else
        {
            std::fprintf(stderr, "unknown argument %s\n", a.c_str());
            return 2;
        }
    }
    if (options.cue.empty())
    {
        std::fprintf(stderr, "usage: nsod <game .cue> [--window] [--hidden] [--mute] [--soft-picture] [--widescreen] [--no-intro] [--out DIR] [--frames N] [--wav FILE] [--memcard FILE | --no-memcard] [--save-at N FILE] [--load-state FILE]\n");
        return 2;
    }
    bozo::ps1::Program boot, game;
    boot.table = boot_table;
    boot.count = boot_table_size;
    boot.routed = boot_routed;
    boot.routedCount = boot_routed_size;
    boot.exe = "SLUS_004.35";
    boot.bind = bindBoot;
    boot.libspu = &noLibspu; // its libspu reaches no native
    boot.libpress.quantCommand = 0x800214f8u; // MDEC_reset(0)'s two default commands
    boot.libpress.scaleCommand = 0x8002157cu;
    game.table = game_table;
    game.count = game_table_size;
    game.routed = game_routed;
    game.routedCount = game_routed_size;
    game.exe = "NINJA.EXE";
    game.bind = bindNatives;
    game.libspu = &gameLibspu;
    std::vector<bozo::ps1::Program> programs;
    if (intro) programs.push_back(boot);
    programs.push_back(game);
    // The port's cheats at each VBlank, and its Exit to desktop (the pause menu, the Game tab: port/nsod_menu.cpp)
    options.onVBlank = [saveAt, saveStatePath](uint64_t frame, const bozo::ps1::Picture &) {
        nsod::menuVBlank();
        if (saveAt && frame == saveAt)
            bozo::ps1::requestSaveState(saveStatePath, [](bool ok, const std::string &message) {
                std::fprintf(stderr, "save state: %s\n", ok ? "saved" : message.c_str());
            });
    };
    // Save states (F5 / F7 in the window, --save-at, --load-state): the runtime's, then the port's pages
    static bozo::state::Sections sections;
    sections.add({"nsod.menu", nsod::serializeMenu, {}});
    options.stateSections = &sections;
    options.stateTag = "SLUS-00435";
    options.stop = &nsod::quitRequested();
    // The memory card (BozoEngine's runtime/ps1/memcard.cpp): the player's saves. A test run has none unless it asks,
    // so its frames are those of a console with no card.
    if (!noMemcard)
    {
        if (memcard.empty() && window && !hidden) memcard = defaultMemcard();
        options.memoryCard[0] = memcard;
    }
    bozo::audio::WavWriter wav;
    if (!wavPath.empty())
    {
        if (!wav.open(wavPath, bozo::ps1::kAudioRate))
        {
            std::fprintf(stderr, "cannot write %s\n", wavPath.c_str());
            return 2;
        }
        options.onAudio = [&wav](const int16_t *frames, size_t count) { wav.write(frames, count); };
    }
    if (window)
    {
#ifdef NSOD_WINDOW
        bozo::ps1::WindowRun run;
        run.title = "Ninja: Shadow of Darkness";
        run.hidden = hidden;
        run.sound = !mute;
        run.glPicture = !softPicture;
        // Widescreen: NINJA.EXE puts its 2D (the HUD, the menus' text) in its ordering table's two nearest entries
        // (docs/RECOMP_NOTES.md section 12), so the engine can widen the 3D and place the 2D on its own.
        bozo::ps1::setUiSlots(2);
        run.widescreen = widescreen;
        // The player's video settings (video.ini in the user folder, the F2 Video tab). A test run (--hidden) keeps the
        // defaults, so a player's settings never change what a test sees.
        if (!hidden)
        {
            bozo::app::video::offerWidescreen(true);
            bozo::app::video::loadAtStartup(1280, 960);
            bozo::app::video::Settings &s = bozo::app::video::edited();
            if (widescreen) s.widescreen = true;
            run.widescreen = s.widescreen;
            // a 4:3 window opened 16:9 for a widescreen start
            if (s.widescreen && s.mode == bozo::app::video::WindowMode::Windowed && s.height > 0 && s.width * 3 == s.height * 4)
                s.width = (s.height * 16 / 9) / 2 * 2;
            run.videoSettings = true;
            // The same settings in the pause menu's VIDEO page (port/nsod_menu.cpp), as the PS2 ports' menus: the
            // frame rate stays 60 (a PS1 picture has nothing to draw between two of the game's frames).
            namespace video = bozo::app::video;
            static const float scales[] = {1.0f, 1.5f, 2.0f, 3.0f, 4.0f};
            static const int samples[] = {0, 2, 4, 8}, smoothing[] = {0, 1, 4, 16};
            auto settings = [] {
                const video::Shared shared = video::shared();
                return shared.open ? shared.applied : video::edited();
            };
            auto nearest = [](auto value, const auto &table) {
                int best = 0;
                for (int k = 0; k < int(std::size(table)); ++k)
                    if (std::abs(double(table[k]) - double(value)) < std::abs(double(table[best]) - double(value)))
                        best = k;
                return best;
            };
            nsod::MenuHost menu;
            menu.video = [=] {
                const video::Settings v = settings();
                return std::vector<nsod::MenuChoice>{
                    {"Widescreen", {"Off", "On"}, v.widescreen ? 1 : 0},
                    {"Resolution", {"1x", "1.5x", "2x", "3x", "4x"}, nearest(v.renderScale, scales)},
                    {"Anti-alias", {"Off", "2x", "4x", "8x"}, nearest(v.antiAliasing, samples)},
                    {"Textures", {"As PS1", "Smooth", "Smooth 4x", "Smooth 16x"}, nearest(v.textureSmoothing, smoothing)},
                    {"Display", {"Window", "Full screen", "Borderless"}, int(v.mode)},
                };
            };
            menu.setVideo = [=](int row, int value) {
                video::Settings v = settings();
                switch (row)
                {
                case 0: v.widescreen = value == 1; break;
                case 1: v.renderScale = scales[value]; break;
                case 2: v.antiAliasing = samples[value]; break;
                case 3: v.textureSmoothing = smoothing[value]; break;
                case 4: v.mode = video::WindowMode(value); break;
                default: return;
                }
                video::post(v, true); // applied at the window's next frame, and saved to video.ini
            };
            nsod::setMenuHost(std::move(menu));
            nsod::registerTabs();
        }
        run.quitAfterFrames = options.frameLimit;
        run.captureDir = captureDir;
        for (const char *q = captureFrames.c_str(); *q;)
        {
            char *e = nullptr;
            const unsigned long long f = std::strtoull(q, &e, 10);
            if (e == q) break;
            run.captureFrames.push_back(f);
            q = *e ? e + 1 : e;
        }
        return bozo::ps1::runWindowed(programs, options, run);
#else
        (void)hidden;
        (void)mute;
        (void)softPicture;
        (void)widescreen;
        (void)captureDir;
        std::fprintf(stderr, "this build has no window (configure with -DNSOD_WINDOW=ON)\n");
        return 2;
#endif
    }
    return bozo::ps1::run(programs, options);
}
