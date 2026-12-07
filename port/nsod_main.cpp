// Ninja: Shadow of Darkness (SLUS-00435) on BozoEngine's PS1 target (docs/ps1-target.md in BozoEngine).
//
// The disc's two programs are lifted from the player's disc at build time (tools/build_port.sh, into a scratch folder:
// never into this repository): SLUS_004.35, the boot program that plays the two movies and starts NINJA.EXE, and
// NINJA.EXE with its level modules. This file binds each program's library functions to the engine's natives (the
// same addresses as port/natives_boot.txt and port/natives.txt, which the lifts route through the dispatcher) and
// runs the disc from its boot program, headless or in the window.
//
//   nsod <game .cue> [--window] [--hidden] [--mute] [--soft-picture] [--no-intro] [--out DIR] [--frames N] [--wav FILE]
//     --window   in BozoEngine's window (built with NSOD_WINDOW); otherwise headless
//     --no-intro NINJA.EXE at once (no boot program, no movies): the regression tests' start
//     --hidden   the window never shown (a test run)
//     --out DIR  the log and per-frame records (a scratch folder)
//     --frames N stop after N VBlanks
//     --capture DIR F1,F2...  (window) save the picture presented after those VBlanks as PNG in DIR (scratch)
//     --mute     (window) no sound device: the sound is still mixed (the game reads its voices back)
//     --soft-picture  (window) show the soft backend's 1x picture instead of drawing at the window's resolution
//     --wav FILE the sound into a WAV file (44.1 kHz stereo; a scratch file)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "bozo/audio/wav.h"
#include "bozo/ps1/ps1.h"
#ifdef NSOD_WINDOW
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
    bool window = false, hidden = false, mute = false, softPicture = false, intro = true;
    std::string captureDir, captureFrames, wavPath;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--window") window = true;
        else if (a == "--hidden") hidden = true;
        else if (a == "--mute") mute = true;
        else if (a == "--soft-picture") softPicture = true;
        else if (a == "--no-intro") intro = false;
        else if (a == "--wav" && i + 1 < argc) wavPath = argv[++i];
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
        std::fprintf(stderr, "usage: nsod <game .cue> [--window] [--hidden] [--mute] [--soft-picture] [--no-intro] [--out DIR] [--frames N] [--wav FILE]\n");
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
        (void)captureDir;
        std::fprintf(stderr, "this build has no window (configure with -DNSOD_WINDOW=ON)\n");
        return 2;
#endif
    }
    return bozo::ps1::run(programs, options);
}
