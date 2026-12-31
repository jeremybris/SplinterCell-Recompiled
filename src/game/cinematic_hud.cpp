// The HUD after one of the game's own scenes, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EPlayerController.uc,
// RestoreHUDStateAfterCinematic): the game brings back the HUD there was before, also that of a scope or gadget Sam has put away
// since, whose picture then stayed on the screen without him using it.
#include <iterator>
#include <string>

#include "script.h"

using script::Get;
using script::Ref;

namespace {

script::Hook g_end{"EPlayerController.ToggleCinematic", [](script::Frame& f) {
    f.Original();
    const Ref pc = f.self, hud = Get<Ref>(pc, "myHUD");
    if (f.Get<bool>("bStart") || !hud || script::Call(hud, "GetStateName").Get<script::Name>().Text() != "s_Slavery") return;
    static const char* const kViews[] = {"s_FirstPersonTargeting", "s_GrabTargeting", "s_HOHTargeting", "s_PlayerBTWTargeting", "s_SplitTargeting",
                                         "s_RappellingTargeting", "s_PlayerSniping", "s_SplitSniping", "s_RappellingSniping", "s_CameraJammerTargeting",
                                         "s_LaserMicTargeting", "s_Zooming", "s_SplitZooming",
                                         // not in the mod's list, but views all the same
                                         "s_OpticCable", "s_RetinalScanner", "s_UsingPalm"};
    const std::string state = script::Call(pc, "GetStateName").Get<script::Name>().Text();
    const Ref master = Get<Ref>(hud, "hud_master");
    const bool zoom = state == "s_Zooming" || state == "s_SplitZooming";
    bool right = false;
    for (size_t i = 0; i < std::size(kViews); ++i) right |= state == kViews[i];
    if (right && master) {
        const bool other = state == "s_OpticCable" || state == "s_RetinalScanner" || state == "s_UsingPalm";
        right = other || master == Get<Ref>(pc, "ActiveGun") || master == Get<Ref>(pc, "EPawn.HandItem") || (zoom && master == Get<Ref>(pc, "GoggleItem"));
    } else right = false;
    if (right) return;
    script::Set(hud, "hud_master", Ref(0));
    script::GotoState(hud, "MainHUD");
}};

}  // namespace
