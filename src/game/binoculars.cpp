// Option: binoculars, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EPlayerController.uc, s_Zooming; EAbstractGoggle.uc, s_Zooming;
// EBinocularView.uc). Sam looks through his goggles with a zoom: the D-pad up and down or the wheel, 14 to 70 degrees, 30 a
// second. The mod has them on the right stick's button in place of the camera's reset. Here a click still resets the camera, and
// holding the button puts them up; another click or the aim button takes them down.
// The state is the game's own for all aiming, which no gadget uses by itself; what the mod's textures show is drawn with
// lines, as the disc has no such textures.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "common/language.h"
#include "common/bindings.h"
#include "common/controls.h"
#include "common/enhanced.h"
#include "gadgets.h"
#include "hud_shown.h"

namespace {

using namespace gadgets;

enhanced::Option g_binoculars{"GADGETS", "binoculars", "BINOCULARS", true};

constexpr float kNear = 14, kFar = 70, kStart = 42;  // degrees
constexpr float kPad = 30, kWheel = 95;              // degrees a second
constexpr float kHold = 0.35f;                       // seconds
constexpr int kRightStick = 210;                     // the key of its button
constexpr const char* kState = "s_Targeting";

bool g_up;       // they are before his eyes
float g_fov;
bool g_button;   // the right stick is held
float g_held;
Ref g_font;      // of this level

void Down(Ref pc) {  // after or before the state is left
    g_up = false;
    Set(pc, "bHideSam", false);
    Call(pc, "SetCameraFOV", {pc, Get<float>(pc, "DesiredFOV", 90)});
    if (const Ref pawn = Get<Ref>(pc, "EPawn")) PlayLater(pawn, "Play_FisherEquipGoggle", 3, 0.1f);
}

void Leave(Ref pc) {
    if (InState(pc, kState)) GotoState(pc, "s_PlayerWalking");
    if (g_up) Down(pc);
}

void Take(Ref pc) {
    const Ref pawn = Get<Ref>(pc, "EPawn");
    if (!InState(pc, "s_PlayerWalking") || !Alive(pawn) || Get<Ref>(pawn, "HandItem") || Get<int>(pawn, "Physics") != 1) return;
    if (Get<bool>(pc, "bInTransition") || Get<bool>(pc, "bInGunTransition") || Get<bool>(pc, "bStopInput")) return;
    if (Listing(pc) || !InState(Get<Ref>(pc, "myHUD"), "MainHUD") || Get<Ref>(pc, "ViewTarget") != pawn) return;
    g_up = true;
    g_fov = kStart;
    GotoState(pc, kState);
    Set(pc, "bHideSam", true);
    Call(Get<Ref>(pc, "m_camera"), "SetMode", {10});
    Call(pc, "SetCameraFOV", {pc, g_fov});
    PlayLater(pawn, "Play_FisherEquipGoggle", 3, 0.1f);
}

OnLevel g_level{[](bool) { g_up = g_button = false, g_held = 0, g_font = 0; }};

Hook g_keys{"EGameInteraction.KeyEvent", [](Frame& f) {
    if (f.Get<int>("Key") == kRightStick) {
        const int action = f.Get<int>("Action");
        if (action == 1) {
            g_button = true, g_held = 0;
            const Ref pc = Get<Ref>(f.self, "EPC");
            if (g_up && pc) {
                Leave(pc);
                g_held = 1;  // not up again in one go
            }
        }
        if (action == 3) g_button = false;
    }
    f.Original();
}};

Tick g_tick{[](const Moment& m) {
    const Ref pc = Player();
    controls::ClaimWheel(controls::WheelFor::Binoculars, pc && g_up && !m.paused);
    if (!pc || m.paused) return;
    if (g_button && Listing(pc)) g_button = false;  // letting go is not heard of in one
    if (g_button && !g_up && g_binoculars.On()) {
        const float before = g_held;
        g_held += m.seconds;
        if (before < kHold && g_held >= kHold) Take(pc);
    }
    if (!InState(pc, kState)) {
        if (g_up) Down(pc);
        return;
    }
    const Ref pawn = Get<Ref>(pc, "EPawn");
    if (!g_up) {  // a saved game has him in it
        Down(pc);
        GotoState(pc, "s_PlayerWalking");
        return;
    }
    if (!g_binoculars.On() || Get<bool>(pc, "bStopInput") || Get<Ref>(pc, "ViewTarget") != pawn || !Alive(pawn) || Get<int>(pawn, "Physics") != 1)
        return Leave(pc);
    float by = 0;
    if (Get<int>(pc, "bDPadUp")) by -= kPad;
    if (Get<int>(pc, "bDPadDown")) by += kPad;
    if (controls::KeyDown(bindings::kWheelUp)) by -= kWheel;
    if (controls::KeyDown(bindings::kWheelDown)) by += kWheel;
    const float now = std::clamp(g_fov + by * m.seconds, kNear, kFar);
    if (now != g_fov) {
        const Ref sound = FindObject("Sound", "Play_StickyCamZoom");  // in levels with such cameras only
        if (sound && !Call(pc, "IsPlaying", {sound}).Get<bool>()) Call(pc, "PlaySound", {sound, 0});
    }
    g_fov = now;
    Call(pc, "SetCameraFOV", {pc, g_fov});
}};

// ---- The state while they are up

Hook g_scope{"EPlayerController.ProcessScope", [](Frame& f) {
    if (g_up && f.In(kState)) return Leave(f.self);
    f.Original();
}};
Hook g_mode{"EPlayerController.s_Targeting.SwitchCameraMode", [](Frame& f) {
    if (!g_up || !f.In(kState)) return f.Original();
    Call(Get<Ref>(f.self, "m_camera"), "SetMode", {10});
}};
Hook g_slow{"EPlayerController.s_Targeting.ReduceCameraSpeed", [](Frame& f) {
    f.Original();
    if (g_up && f.In(kState)) f.Set("turnMul", g_fov / Get<float>(f.self, "DesiredFOV", 90) * 0.5f);
}};
Hook g_end{"EPlayerController.s_Targeting.EndState", [](Frame& f) {
    if (!g_up || !f.In(kState)) return f.Original();
    Set(f.self, "m_useTarget", false);  // the rest puts a weapon away and takes the page that is on the screen off it
}};
// with the rifle chosen the state has the quick inventory, for its launcher
Hook g_quick{"EPlayerController.s_Targeting.CanAccessQuick", [](Frame& f) {
    if (g_up && f.In(kState)) return f.Return(false);
    f.Original();
}};
// no weapon is drawn, no jump
Hook g_input{"PlayerInput.PlayerInput", [](Frame& f) {
    f.Original();
    if (!g_up) return;
    const Ref pc = OuterOf(f.self);
    for (const char* button : {"bFire", "bAltFire", "bJump"}) Set(pc, button, 0);
}};

// ---- The picture

struct Pen {
    Ref canvas, tgame;
    int pixel;
    void Color(int r, int g, int b, int a = 255) const {
        Call(canvas, "SetDrawColor", {uint8_t(r), uint8_t(g), uint8_t(b), uint8_t(a)});
    }
    void Box(float x, float y, float w, float h) const {
        Call(canvas, "SetPos", {x, y});
        Call(tgame, "DrawTileFromManager", {canvas, pixel, w, h, 0.0f, 0.0f, 1.0f, 1.0f});
    }
    void Text(const std::string& text, float x, float y, float align) const {  // align 0 left, 0.5 middle, 1 right
        const float width = Call(canvas, "TextSize", {text}).Out<float>("XL");
        Call(canvas, "SetPos", {x - width * align, y});
        Call(canvas, "DrawText", {text});
    }
    void Corner(int texture, bool right, bool down) const {
        const float w = float(Call(tgame, "GetWidth", {texture}).Get<int>()), h = float(Call(tgame, "GetHeight", {texture}).Get<int>());
        Call(canvas, "SetPos", {right ? 640 - w : 0.0f, down ? 480 - h : 0.0f});
        Call(tgame, "DrawTileFromManager", {canvas, texture, w, h, right ? w : 0.0f, down ? h : 0.0f, right ? -w : w, down ? -h : h});
    }
};

void Compass(const Pen& pen, Ref pc) {
    constexpr const char* kNames[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    float turn = float(Get<Rotator>(pc, "Rotation").yaw & 65535) / 65536;
    if (MapName().starts_with("1_2")) turn += 0.25f;  // its east wing lies to the east then, as in the mod
    turn -= std::floor(turn);
    constexpr float kMiddle = 320, kTop = 402, kHalf = 110, kStep = 75;  // from one name to the next
    const float at = turn * 8;
    pen.Box(kMiddle - kHalf, kTop + 16, kHalf * 2, 1);
    pen.Box(kMiddle, kTop + 13, 1, 7);
    for (int i = int(std::floor(at)) - 2; i <= int(at) + 3; ++i) {
        for (int part = 0; part < 5; ++part) {
            const float x = kMiddle + (float(i) + float(part) / 5 - at) * kStep;
            if (std::fabs(x - kMiddle) < kHalf) pen.Box(x, kTop + (part ? 18.0f : 17.0f), 1, part ? 3.0f : 6.0f);
        }
        const float x = kMiddle + (float(i) - at) * kStep;
        if (std::fabs(x - kMiddle) < kHalf - 8) pen.Text(language::Text(kNames[i & 7]), x, kTop, 0.5f);
    }
}

Hook g_draw{"EchelonMainHUD.DrawMainHUD", [](Frame& f) {
    const Ref pc = g_up ? Player() : 0;
    if (!pc) return f.Original();
    const Ref canvas = f.Get<Ref>("Canvas"), tgame = Get<Ref>(Level(), "TGAME");
    if (!canvas || !tgame || !hud::Shown(hud::Part::Scope)) return f.Original();
    const Pen pen{canvas, tgame, Get<int>(tgame, "pixel")};
    Set(canvas, "Style", 5);
    pen.Color(128, 128, 128);
    const int border = Get<int>(tgame, "svf2_bordernoir");
    for (const bool right : {false, true})
        for (const bool down : {false, true}) pen.Corner(border, right, down);
    if (!g_font) g_font = FindObject("Font", "EHUDFont");
    if (g_font) Set(canvas, "Font", g_font);
    pen.Color(98, 143, 95, 255);
    pen.Box(125, 240, 150, 1);
    pen.Box(365, 240, 150, 1);
    for (const float y : {150.0f, 290.0f}) pen.Box(320, y, 1, 40);
    char text[32];
    const Vector to = Get<Vector>(pc, "m_targetLocation"), from = Get<Vector>(pc, "Location");
    const float distance = std::sqrt((to.x - from.x) * (to.x - from.x) + (to.y - from.y) * (to.y - from.y) + (to.z - from.z) * (to.z - from.z)) / 100;
    if (Get<Ref>(pc, "m_targetActor")) std::snprintf(text, sizeof text, "%.2f M", distance);
    else std::snprintf(text, sizeof text, "- M");
    pen.Text(text, 505, 248, 1);
    std::snprintf(text, sizeof text, "%.1fX", 1 / std::tan(g_fov * 3.14159265f / 360));
    pen.Text(text, 135, 248, 0);
    Compass(pen, pc);
    Set(canvas, "Style", 1);
    if (const Ref box = Get<Ref>(f.self, "CommunicationBox")) Call(box, "Draw", {canvas});
}};

}  // namespace
