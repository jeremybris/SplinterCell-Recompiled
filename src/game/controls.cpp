// The game's side of the keyboard and mouse: before the game reads the pads it is seen what the player is doing, so that the
// keys can mean what they should there (common/controls.h), and after it what a pad cannot say is done here.
//
// After SCDA-XBERecomp's game/views.cpp, game/mouse.cpp and game/keypad.cpp (MIT, (c) 2026 TGP482, Joshhhuaaa).
#include "controls.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>

#include "common/controls.h"
#include "core/log.h"
#include "menu.h"
#include "unreal.h"

using namespace kernel;
using namespace menu_ui;
using controls::View;

namespace {

constexpr uint32_t kClient = 0x18, kPlayer = 0x34, kEngine = 0x2C;  // of the viewport, the last of its client
constexpr uint32_t kInputEvent = 0x78;                              // of the engine's virtual functions

bool OneOf(const std::string& s, std::initializer_list<const char*> list) {
    return std::any_of(list.begin(), list.end(), [&](const char* x) { return unreal::Same(s, x); });
}

// the sticky or diversion camera the player looks through, 0 for none
uint32_t AirCamera(uint32_t player) {
    const uint32_t target = unreal::Object(player, "ViewTarget");
    return unreal::IsA(target, "EAirCamera") && unreal::Same(unreal::StateOf(target), "S_Camera") ? target : 0;
}

// the optic cable in use, 0 for none
uint32_t OpticCable(uint32_t player) {
    if (unreal::StateOf(player) != "s_OpticCable") return 0;
    const uint32_t item = unreal::Object(unreal::Object(player, "EPawn"), "HandItem");
    return unreal::IsA(item, "EOpticCable") && unreal::StateOf(item) == "s_Sneaking" ? item : 0;
}

bool Aiming(const std::string& state) {
    return OneOf(state, {"s_Targeting", "s_FirstPersonTargeting", "s_PlayerBTWTargeting", "s_GrabTargeting", "s_RappellingTargeting",
                         "s_SplitTargeting", "s_HOHTargeting", "s_CameraJammerTargeting", "s_LaserMicTargeting", "s_PlayerSniping",
                         "s_RappellingSniping", "s_SplitSniping", "s_Throw"});
}

View Look(uint32_t player) {
    const uint32_t hud = unreal::Object(player, "myHUD");
    const std::string page = unreal::StateOf(hud);
    if (page == "s_MainMenu") return unreal::StateOf(unreal::Object(hud, "MainMenuHUD")) == "s_KeyBoard" ? View::Typing : View::Menu;
    if (page == "QuickInventory") return View::List;
    if (OneOf(page, {"s_GameMenu", "s_Mission", "s_Training", "s_TrainingFailed", "s_QuickSaveMenu", "s_QuickLoadMenu"})) return View::Menu;
    if (unreal::StateOf(unreal::Object(player, "egi")) == "s_GameInteractionMenu") return View::List;
    const std::string state = unreal::StateOf(player);
    if (AirCamera(player) || OpticCable(player)) return View::BackOut;
    if (state == "s_PickLock") return View::Lockpick;
    if (state == "s_KeyPadInteract") return View::Keypad;
    if (Aiming(state)) return View::Aim;
    if (OneOf(state, {"s_PlayerWalking", "s_Carry", "s_Grab"})) return View::Walk;
    return View::Full;
}

// The pause menu shows its three tabs and none of their pages. Its handlers 0x15A39B, 0x15A7F1 and 0x15F156 ask the same.
bool AtTabs(uint32_t player) {
    const uint32_t hud = unreal::Object(player, "myHUD");
    if (!unreal::Same(unreal::StateOf(hud), "s_GameMenu")) return false;
    const uint32_t menu = unreal::Object(hud, "GameMenuHUD");
    const std::string page = unreal::StateOf(menu);
    if (unreal::Same(page, "s_Inventory")) return R32(menu + 0x440) == ~0u;
    if (unreal::Same(page, "s_GameInfo")) return R32(menu + 0x3CC) == ~0u;
    return unreal::Same(page, "s_MainMenu") && R32(menu + 0x3B4) == ~0u && !(R32(menu + 0x37C) & 1) && !(R32(menu + 0x3AC) & 1);
}

}  // namespace

namespace game_controls {

void Tap(X86Context& ctx, uint32_t viewport, uint32_t key) {
    const uint32_t engine = R32(R32(viewport + kClient) + kEngine);
    for (uint32_t event : {uint32_t(kPress), uint32_t(kRelease)}) Virtual(ctx, engine, kInputEvent, {viewport, key, event, Bits(1.0f)});
}

float CameraDamping(uint32_t player) {
    if (const uint32_t camera = AirCamera(player)) return unreal::Float(camera, "MaxDamping", 0);
    if (const uint32_t cable = OpticCable(player)) return unreal::Float(cable, "Damping", 0);
    return 0;
}

float Zoom(uint32_t player) {
    const float now = unreal::Float(player, "FovAngle", 0), normal = unreal::Float(player, "DesiredFOV", 0);
    if (now <= 1 || normal <= now || normal >= 170) return 1;
    constexpr float kHalf = 3.14159265f / 360.0f;
    return std::tan(now * kHalf) / std::tan(normal * kHalf);
}

bool Aiming(uint32_t player) { return ::Aiming(unreal::StateOf(player)); }

}  // namespace game_controls

// UXboxViewport::UpdateInput 0x12440 (this = viewport; seconds; ret 4), once a frame: reads the pads and hands their buttons to
// the game
X86_EXTERN_FUNC(__imp__sub_00012440);
X86_FUNC(sub_00012440) {
    const uint32_t viewport = ctx.ecx, player = R32(viewport + kPlayer);
    controls::SetView(Look(player), AtTabs(player));
    static std::string was;
    const std::string now = unreal::StateOf(player) + " / " + unreal::StateOf(unreal::Object(player, "myHUD"));
    if (now != was) LOGI("controls: player %s", (was = now).c_str());
    __imp__sub_00012440(ctx, base);

    for (int n = controls::TakeWheel(); n; n += n > 0 ? -1 : 1) game_controls::Tap(ctx, viewport, n > 0 ? 0xD4 : 0xD6);  // D-pad up, down
}
