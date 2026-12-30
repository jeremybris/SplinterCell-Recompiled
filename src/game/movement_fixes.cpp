// Fixes to climbing and sliding, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EPlayerController.uc, s_Fence and s_ZipLine)
#include <utility>

#include "script.h"

namespace {

using script::Get;

// Over a fence Sam lands on its other side with the speed he had, and slid along it for a moment: the first moves wait for him
// to hang still.
struct Fence {
    bool climbing = false;  // in one of its animations, and not yet over
    float wait = 0;
};
script::Store<Fence> g_fence{"fence"};

script::Hook g_climb{"EPlayerController.s_Fence.PlayerMove", [](script::Frame& f) {
    Fence& fence = g_fence[f.self];
    const bool over = Get<bool>(f.self, "m_didCrossFence");
    if (Get<bool>(f.self, "bInTransition")) {
        fence = {!over, 0};
        return f.Original();
    }
    if (std::exchange(fence.climbing, false) && over) fence.wait = 0.1f;
    if (fence.wait <= 0) return f.Original();
    fence.wait -= f.Get<float>("DeltaTime");
    script::Set(f.self, "EPawn.Acceleration", script::Vector{});
    script::Call(f.self, "KillPawnSpeed");
}};
script::Hook g_on{"EPlayerController.s_Fence.BeginState", [](script::Frame& f) {
    g_fence[f.self] = {};
    f.Original();
}};

// Whoever took hold of a zipline crouching had his legs up without the button, and came down crouched. On the way the button
// counts again only when the last change of pose is over.
struct Line {
    float wait = 0;
};
script::Store<Line> g_line{"zipline"};

void Stand(script::Frame& f) {
    g_line[f.self] = {};
    script::Set(f.self, "EPawn.bWantsToCrouch", false);
    f.Original();
}
script::Hook g_begin{"EPlayerController.s_ZipLine.BeginState", Stand};
script::Hook g_end{"EPlayerController.s_ZipLine.EndState", Stand};

script::Hook g_legs{"EPlayerController.s_ZipLine.CheckForCrouch", [](script::Frame& f) {
    Line& line = g_line[f.self];
    line.wait -= Get<float>(f.self, "Level.m_dT");
    const bool pressed = Get<int>(f.self, "bDuck") > 0;
    if (pressed && line.wait > 0) return void(script::Set(f.self, "bDuck", 0));
    if (pressed) line.wait = 0.75f;
    f.Original();
}};

}  // namespace
