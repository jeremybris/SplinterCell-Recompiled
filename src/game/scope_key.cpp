// Two keys of their own. SCOPE goes into the rifle's scope and out of it, which is the jump key's work while aiming, and does
// nothing else but take the binoculars down. CAMERA STANDS STILL leaves the camera where it is until it is pressed again, for pictures; it has no key at first.
//
// After Enhanced SC (MIT, (c) 2026 Joshhhuaaa; its key for the sniper view, and FixCam in EPlayerController.uc).
#include "common/bindings.h"
#include "common/controls.h"
#include "gadgets.h"
#include "script.h"
#include "unreal.h"

namespace {

void Scope(script::Ref player) {
    const std::string state = unreal::StateOf(player);
    for (const char* s : {"s_FirstPersonTargeting", "s_PlayerSniping", "s_RappellingTargeting", "s_RappellingSniping", "s_SplitTargeting",
                          "s_SplitSniping"})
        if (unreal::Same(state, s)) script::Set(player, "bPressedJump", true);
    // no gadget's state: the binoculars'. With some layouts this is the button that put them up
    if (unreal::Same(state, "s_Targeting")) script::Call(player, "ProcessScope");
}

void StillCamera(script::Ref player) {
    const script::Ref camera = script::Get<script::Ref>(player, "m_camera");
    if (!camera) return;
    const std::string state = unreal::StateOf(camera);
    if (unreal::Same(state, "s_Fixed")) script::GotoState(camera, "s_Following");
    else if (unreal::Same(state, "s_Following")) script::GotoState(camera, "s_Fixed");
}

script::Tick g_tick{[](const script::Moment& m) {
    const bool scope = controls::TakeAction(bindings::kScope), still = controls::TakeAction(bindings::kStillCamera);
    if ((!scope && !still) || m.paused) return;
    const script::Ref player = script::Player();
    if (!player || script::Get<bool>(player, "bStopInput")) return;  // a cinematic has the camera
    if (scope && !gadgets::Listing(player)) Scope(player);
    if (still) StillCamera(player);
}};

}  // namespace
