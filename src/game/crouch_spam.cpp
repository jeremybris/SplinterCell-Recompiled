// Half a second between two changes of stance: hammering the crouch key made Sam flicker
// between standing and crouching, and roll again out of a roll. A press that comes too early counts when the time is over, if the
// key is still down by then.
//
// From Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EPlayerController.uc, ReadyForCrouch). The zipline's wait is in movement_fixes.cpp.
#include "script.h"

namespace {

constexpr float kWait = 0.5f, kNever = -10.0f;
float g_last = kNever;

script::OnLevel g_level{[](bool) { g_last = kNever; }};

bool Ready(float& last, float wait) {
    const float now = script::Get<float>(script::Level(), "TimeSeconds");
    if (now < last) last = kNever;
    return now - last > wait;
}
void Done(float& last) { last = script::Get<float>(script::Level(), "TimeSeconds"); }

script::Hook g_stance{"EPlayerController.CheckForCrouch", [](script::Frame& f) {
    if (script::Get<int>(f.self, "bDuck") <= 0) return f.Original();
    if (!Ready(g_last, kWait)) return;
    Done(g_last);
    f.Original();
}};

// the roll is asked for by the same key, in the middle of this function
script::Hook g_roll{"EPlayerController.s_PlayerWalking.PlayerMove", [](script::Frame& f) {
    const int duck = script::Get<int>(f.self, "bDuck");
    if (duck <= 0) return f.Original();
    if (Ready(g_last, kWait)) {
        f.Original();
        if (f.In("s_Roll")) Done(g_last);
        return;
    }
    script::Set(f.self, "bDuck", 0);
    f.Original();
    script::Set(f.self, "bDuck", duck);
}};

}  // namespace
