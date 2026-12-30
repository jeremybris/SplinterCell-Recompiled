// The cameras Sam throws or shoots, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EStickyCamera.uc and EDiversionCamera.uc:
// Tick of s_Camera). CROUCH to leave their view is in leave_gadgets.cpp.
// - switching from night to heat vision and back in a sticky camera is heard, as with the goggles: it was silent
// - option: the camera that makes noises has them on X, which on the console is on B, and B leaves it like the others
#include "common/enhanced.h"
#include "gadgets.h"

namespace {

using namespace gadgets;

enhanced::Option g_noise{"GADGETS", "diversion_noise_on_x", "DIVERSION CAMERA NOISE", {"B BUTTON", "X BUTTON"}, 0};
bool g_wanted;  // X was pressed

constexpr int kNormal = 5;

Hook g_sticky{"EStickyCamera.S_Camera.Tick", [](Frame& f) {
    const int before = Get<int>(f.self, "RenderingMode");
    f.Original();
    const int now = Get<int>(f.self, "RenderingMode");
    if (now != before && now != kNormal && before != kNormal) Play(f.self, "Play_FisherSwitchGoggle", 3);
}};

Ref Diversion(Ref pc) {
    const Ref seen = Get<Ref>(pc, "ViewTarget");
    return seen && Has(seen, "GazCloud") && InState(seen, "S_Camera") ? seen : 0;
}

Hook g_scope{"EPlayerController.Scope", [](Frame& f) {
    if (g_noise.Value() == 1 && Diversion(f.self)) {
        g_wanted = !Get<Ref>(Level(), "Pauser") && !Get<bool>(f.self, "bStopInput");
        return;
    }
    f.Original();
}};

Hook g_diversion{"EDiversionCamera.S_Camera.Tick", [](Frame& f) {
    const Ref pc = Get<Ref>(f.self, "EPC");
    if (g_noise.Value() == 1 && pc) {
        if (Get<int>(pc, "bDuck")) {
            Set(pc, "bDuck", 0);
            Call(f.self, "GiveView", {true});
            return;
        }
        if (g_wanted) Set(pc, "bDuck", 1);  // what the camera takes for its noise
    }
    g_wanted = false;
    f.Original();
}};

// the letter in the view's list of buttons
Native g_letter{"DiversionNoiseOnX", [](Frame& f) { f.Return(g_noise.Value() == 1); }};
Patch g_view{"EDiversionView.DrawButtons", "19 00 p:EDiversionView.DrawButtons.Canvas @6 00 61 D1 1F s:B 16", "07 @append cpp:DiversionNoiseOnX 06 @516",
             "19 00 p:EDiversionView.DrawButtons.Canvas @6 00 61 D1 1F s:B 16 06 @284 19 00 p:EDiversionView.DrawButtons.Canvas @6 00 61 D1 1F s:X 16 06 @284"};

}  // namespace
