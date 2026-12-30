// Option: Sam whistles and guards come to look, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EPlayerController.uc, Whistle): the
// noise of the diversion camera, heard 7.5 metres away. The console has that sound only in levels with such cameras: elsewhere
// it is the whistling of the guards. On a key of its own, and on what changes the rate of fire (the left
// stick pressed in, V) while he has no gun in his hands, where that does nothing.
#include "common/controls.h"
#include "common/enhanced.h"
#include "gadgets.h"

namespace {

using namespace gadgets;

enhanced::Option g_whistle{"GADGETS", "whistle", "WHISTLE", true};
enhanced::Option g_key{"GADGETS", "whistle_key", "WHISTLE KEY", {"NONE", "H", "B", "X", "U", "MOUSE 4", "MOUSE 5"}, 1};
constexpr int kKeys[] = {0, 'H', 'B', 'X', 'U', 5, 6};

constexpr float kTune = 1.2f;  // of a whistling that goes on for 8 seconds

struct Last {
    float at = -10, stop = 0;  // seconds left
};
Store<Last> g_last{"whistle"};

void Whistle(Ref pc) {
    const Ref pawn = Get<Ref>(pc, "EPawn"), level = Level();
    if (!g_whistle.On() || !Alive(pawn) || Get<Ref>(level, "Pauser") || Get<bool>(pc, "bStopInput")) return;
    if (Get<Ref>(pc, "ViewTarget") != pawn || Listing(pc)) return;  // he looks through a camera, or at a list
    const float now = Get<float>(level, "TimeSeconds");
    Last& last = g_last[pc];
    if (now - last.at <= 1 && now >= last.at) return;
    if (Call(pawn, "IsPawnTalking").Get<bool>()) return;
    last.at = now;
    Ref sound = FindObject("Sound", "Play_Random_StickyCamNoise");
    if (!sound && (sound = FindObject("Sound", "Play_GenericWhistle1"))) last.stop = kTune;
    if (sound) Call(pawn, "PlaySound", {sound, 3});
    Call(pawn, "MakeNoise", {750.0f, 4});
}

Hook g_stick{"EPlayerController.SwitchROF", [](Frame& f) {
    const Ref gun = Get<Ref>(f.self, "ActiveGun");
    if (!gun || Get<Ref>(f.self, "EPawn.HandItem") != gun) Whistle(f.self);
    f.Original();
}};

Tick g_tick{[](const Moment& m) {
    if (const Ref pc = Player()) {
        Last& last = g_last[pc];
        const Ref sound = last.stop > 0 && (last.stop -= m.seconds) <= 0 ? FindObject("Sound", "Play_GenericWhistle1") : 0;
        if (sound) Call(Get<Ref>(pc, "EPawn"), "StopSound", {sound, 0.3f});
    }
    static bool down;
    const int key = kKeys[g_key.Value()];
    const bool now = key && controls::KeyDown(key);
    if (now && !down && !m.paused)
        if (const Ref pc = Player()) Whistle(pc);
    down = now;
}};

}  // namespace
