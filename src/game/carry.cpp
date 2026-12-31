// Switches with full hands, and dropping a body by the jump button, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa;
// EPlayerController.uc, s_Carry and s_FirstPersonTargeting). Without it a switch or a lift's button can be pressed neither with
// a weapon drawn nor with somebody over the shoulder.
#include "script.h"

namespace {

using script::Get;
using script::Ref;

// The box is asked for again in every frame, so what may not be in it goes by itself. A window or a trap is a kind of trigger
// too, and those move Sam.
bool Switch(Ref interaction) { return interaction && script::PathOf(script::ClassOf(interaction)) == "ETriggerInteraction"; }

script::Hook g_armed{"EPlayerController.s_FirstPersonTargeting.CanAddInteract", [](script::Frame& f) {
    f.Original();
    if (Switch(f.Get<Ref>("IntObj"))) f.Return(true);
}};

script::Hook g_carrying{"EPlayerController.s_Carry.CanAddInteract", [](script::Frame& f) {
    f.Original();
    if (Switch(f.Get<Ref>("IntObj")) && !Get<bool>(f.self, "bInTransition")) f.Return(true);
}};

constexpr int kFalling = 2;
script::Hook g_can{"EPlayerController.CanInteract", [](script::Frame& f) {
    f.Original();
    if (f.In("s_Carry")) f.Return(!Get<bool>(f.self, "bInTransition") && Get<int>(f.self, "EPawn.Physics") != kFalling);
}};

// it would put him into s_PlayerWalking
script::Hook g_after{"EPlayerController.ReturnFromInteraction", [](script::Frame& f) {
    if (!f.In("s_Carry") && !f.In("s_FirstPersonTargeting")) f.Original();
}};

// The quick drop is the one for drawing a weapon, which this must not do at its end.
bool g_only_drop = false;

script::Hook g_jump{"EPlayerController.s_Carry.PlayerMove", [](script::Frame& f) {
    if (Get<bool>(f.self, "bPressedJump") && !Get<bool>(f.self, "bInTransition") && Get<int>(f.self, "EPawn.Physics") != kFalling) {
        script::Set(f.self, "bPressedJump", false);
        g_only_drop = true;
        script::GotoState(f.self, "s_Carry", "QuickDrop");
        return;
    }
    f.Original();
}};
script::Hook g_drawn{"EPlayerController.OnGroundScope", [](script::Frame& f) {
    if (g_only_drop && f.In("s_Carry")) return script::GotoState(f.self, "s_PlayerWalking");
    f.Original();
}};
script::Hook g_end{"EPlayerController.s_Carry.EndState", [](script::Frame& f) {
    g_only_drop = false;
    f.Original();
}};

}  // namespace
