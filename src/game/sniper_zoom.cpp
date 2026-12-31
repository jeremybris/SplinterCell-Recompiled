// The SC-20K's scope, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa):
//  - three magnifications in place of the strongest alone, by the D-pad up and down or the wheel (ESniperGun.uc, ZoomIn and
//    ZoomOut; the values are those of its EF2000)
//  - crouched, Sam walks as much slower with it as he does without (EPlayerController.uc, s_PlayerSniping.GetGroundSpeed)
//  - it goes on swaying while the game takes no input, but for its own scenes (EPlayerController.uc, PlayerCalcView and
//    UpdateCameraRotation)
#include <algorithm>
#include <cmath>

#include "common/controls.h"
#include "common/enhanced.h"
#include "script.h"
#include "unreal.h"

namespace {

using script::Get;
using script::Ref;

enhanced::Option g_levels{"WEAPONS", "scope_zoom_levels", "SC-20K ZOOM LEVELS", true};
constexpr float kFov[] = {45, 23, 14};  // of view, in degrees
constexpr int kLast = 2;                // the game's only one

// The game keeps its values in FOVs, which has one here. It is the one in use that is written there, for all that asks GetZoom.
void Show(Ref gun, int level) {
    const Ref controller = Get<Ref>(gun, "Controller");
    script::Set(gun, "FOVs[0]", kFov[level]);
    if (controller) script::Call(controller, "SetCameraFOV", {controller, kFov[level]});
}

bool Ours(Ref gun) { return gun && gun == Get<Ref>(script::Player(), "MainGun") && script::Count(gun, "FOVs") == 1; }

script::Store<int> g_level{"scope_zoom", script::kSaved};  // of the gun

script::Hook g_scope{"ESniperGun.SetSniperMode", [](script::Frame& f) {
    const bool on = f.Get<bool>("bIsSniping");
    f.Original();
    if (!Ours(f.self)) return;
    g_level[f.self] = on && g_levels.On() ? 0 : kLast;
    if (on) Show(f.self, g_level[f.self]);
    else script::Set(f.self, "FOVs[0]", kFov[kLast]);
}};

script::Tick g_keys{[](const script::Moment& m) {
    static bool up = false, down = false;
    const Ref player = script::Player(), gun = Get<Ref>(player, "MainGun");
    const bool scope = Ours(gun) && Get<bool>(gun, "bSniperMode") && Get<Ref>(player, "ActiveGun") == gun;
    const bool ready = scope && g_levels.On() && !m.paused && !Get<bool>(player, "bStopInput");
    const int wheel = controls::ClaimWheel(controls::WheelFor::Scope, ready);
    const bool was_up = up, was_down = down;
    up = Get<int>(player, "bDPadUp") != 0, down = Get<int>(player, "bDPadDown") != 0;
    if (!scope) return;
    int& level = g_level[gun];
    int next = level;
    if (!g_levels.On()) next = kLast;  // turned off meanwhile
    else if (ready) next += (up && !was_up) - (down && !was_down) + wheel;
    next = std::clamp(next, 0, kLast);
    if (next == level) return;
    level = next;
    Show(gun, level);
    if (const Ref sound = script::FindObject("Sound", "Play_FisherEquipStickyCam")) script::Call(script::PlayerPawn(), "PlaySound", {sound, 0});
}};

script::Hook g_speed{"EPlayerController.s_PlayerSniping.GetGroundSpeed", [](script::Frame& f) {
    f.Original();
    float speed = 0;
    script::Read(f.Returned(), speed);
    const float standing = Get<float>(f.self, "m_speedWalkFP"), crouched = Get<float>(f.self, "m_speedWalkFPCr");
    if (Get<bool>(f.self, "EPawn.bIsCrouched") && standing > 0 && crouched > 0 && crouched < standing) f.Return(speed * crouched / standing);
}};

#define CINEMATIC_FOR_BLOCKED(function)                                                                                   \
    {                                                                                                                       \
        function, "16 18 @9 81 2D 01 p:PlayerController.bStopInput 16", "16 18 @9 81 2D 01 p:EPlayerController.bInCinematic 16" \
    }
script::Patch g_view CINEMATIC_FOR_BLOCKED("EPlayerController.PlayerCalcView");
script::Patch g_rotation CINEMATIC_FOR_BLOCKED("EPlayerController.UpdateCameraRotation");

}  // namespace
