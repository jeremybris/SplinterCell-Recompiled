// Music, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EMusic.uc, bDisableAlertSound; src/fixes/save_music_volume.cpp):
// - the blow that announces the music of an alert can be left out;
// - the music does not get quieter with every save made while the game is paused: the pause turns it down, and the save kept that
//   as the volume to come back to.
#include "common/enhanced.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
#include "script.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

enhanced::Option g_blow{"SOUND", "alert_sound", "SOUND BEFORE ALERT MUSIC", true};

script::Hook g_request{"EMusic.SendMusicRequest", [](script::Frame& f) {
    if (!g_blow.On()) f.Set("DontPlayPunch", true);
    f.Original();
}};

}  // namespace

// 0x26100, SaveAudio (this = the audio system; no arguments) writes what is playing and the three volumes into the LevelInfo.
// PauseSound (0x23650) keeps the volumes there were and turns the music down
X86_EXTERN_FUNC(__imp__sub_00026100);
X86_FUNC(sub_00026100) {
    constexpr uint32_t kEngine = 0x2DA764, kPaused = 0x64, kBefore = 0xB0, kSaved = 0x354;
    const uint32_t audio = ctx.ecx;
    __imp__sub_00026100(ctx, base);
    if (!R32(audio + kPaused)) return;
    const uint32_t level = R32(R32(R32(R32(R32(kEngine) + 0x34) + 0x60) + 0x2C));
    for (uint32_t i = 0; i < 3; ++i) W32(level + kSaved + 4 * i, R32(audio + kBefore + 4 * i));
}
