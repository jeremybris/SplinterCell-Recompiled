// The laser microphone, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; ELaserMic.uc, s_Microiing; ELaserMicView.uc, DrawBottomBar;
// EPlayerController.uc, s_LaserMicTargeting). Two options:
// - zoom with the D-pad up and down or the wheel, as in a sticky camera; the picture says how far. The console has one distance
// - night and heat vision work in it
#include <algorithm>
#include <cmath>
#include <string>

#include "common/bindings.h"
#include "common/controls.h"
#include "common/enhanced.h"
#include "gadgets.h"

namespace {

using namespace gadgets;

enhanced::Option g_zoom{"GADGETS", "laser_mic_zoom", "ZOOM IN LASER MICROPHONE", true};
enhanced::Option g_visions{"GADGETS", "laser_mic_visions", "VISIONS IN LASER MICROPHONE", false};

constexpr float kNear = 14, kFar = 70, kStart = 42, kConsole = 30;  // degrees
constexpr float kPad = 30, kWheel = 95;                             // degrees a second

struct Mic {
    float fov = kConsole;
    int own = 0;  // 1: the view has an entry of its own among the cameras, 2: it is the player's, which the goggles change
};
Store<Mic> g_mic{"laser_mic", kSaved};

Ref PlayerOf(Ref mic) { return Get<Ref>(mic, "Controller"); }

void Give(Ref mic, Ref pc, Mic& m) {
    const int own = g_visions.On() ? 2 : 1;
    if (own != m.own) {
        if (own == 2) Call(pc, "PopCamera", {mic});
        else if (m.own == 2) Call(pc, "SetCameraFOV", {pc, Get<float>(pc, "DesiredFOV", 90)});
        m.own = own;
    }
    Call(pc, "SetCameraFOV", {own == 2 ? pc : mic, m.fov});
}

Hook g_begin{"ELaserMic.s_Microiing.BeginState", [](Frame& f) {
    f.Original();
    const Ref pc = PlayerOf(f.self);
    if (!pc) return;
    Mic& m = g_mic[f.self];
    m = {g_zoom.On() ? kStart : kConsole, 1};
    Give(f.self, pc, m);
}};

Hook g_end{"ELaserMic.s_Microiing.EndState", [](Frame& f) {
    const Ref pc = PlayerOf(f.self);
    Mic& m = g_mic[f.self];
    if (pc && m.own == 2) Call(pc, "SetCameraFOV", {pc, Get<float>(pc, "DesiredFOV", 90)});
    m.own = 0;
    f.Original();
}};

Hook g_tick{"ELaserMic.s_Microiing.Tick", [](Frame& f) {
    f.Original();
    const Ref pc = PlayerOf(f.self);
    if (!pc) return;
    Mic& m = g_mic[f.self];
    if (g_zoom.On()) {
        const float seconds = f.Get<float>("DeltaTime");
        float by = 0;
        if (Get<int>(pc, "bDPadUp")) by -= kPad;
        if (Get<int>(pc, "bDPadDown")) by += kPad;
        if (controls::KeyDown(bindings::kWheelUp)) by -= kWheel;
        if (controls::KeyDown(bindings::kWheelDown)) by += kWheel;
        const float now = std::clamp(m.fov + by * seconds, kNear, kFar);
        if (now != m.fov) {
            const Ref sound = FindObject("Sound", "Play_StickyCamZoom");  // in levels with such cameras only
            if (sound && !Call(pc, "IsPlaying", {sound}).Get<bool>()) Call(pc, "PlaySound", {sound, 0});
        }
        m.fov = now;
    } else {
        m.fov = kConsole;
    }
    Give(f.self, pc, m);
}};

Ref MicOf(Ref pc) {
    const Ref item = Get<Ref>(pc, "EPawn.HandItem");
    return item && InState(item, "s_Microiing") ? item : 0;
}

// the wheel does not change the walking speed as well
Tick g_wheel{[](const Moment& m) {
    const Ref pc = Player();
    controls::ClaimWheel(controls::WheelFor::LaserMic, pc && !m.paused && g_zoom.On() && MicOf(pc));
}};

Hook g_speed{"EPlayerController.s_LaserMicTargeting.ReduceCameraSpeed", [](Frame& f) {
    f.Original();
    if (const Ref mic = g_zoom.On() ? MicOf(f.self) : 0) f.Set("turnMul", g_mic[mic].fov / Get<float>(f.self, "DesiredFOV", 90) * 0.5f);
}};

// the state has an empty one
Hook g_goggles{"EPlayerController.s_LaserMicTargeting.ProcessHeadSet", [](Frame& f) {
    if (g_visions.On()) CallFunction(f.self, Find("EPlayerController.ProcessHeadSet"), {f.Get<float>("i")});
}};

// "ZOOM: 4X", in the game's language
Native g_text{"LaserMicZoom", [](Frame& f) {
    std::string text = Call(f.Get<Ref>("Canvas"), "LocalizeStr", {"ZOOM_4X"}).Get<std::string>();
    const Ref mic = Get<Ref>(f.self, "Mic");
    const size_t at = text.rfind('4');
    if (g_zoom.On() && mic && at != std::string::npos)
        text.replace(at, 1, std::to_string(std::max(1, int(1 / std::tan(g_mic[mic].fov * 3.14159265f / 360)))));
    f.Return(text);
}};
Patch g_patch{"ELaserMicView.DrawBottomBar",
              "0F 00 p:ELaserMicView.DrawBottomBar.Text 19 00 p:ELaserMicView.DrawBottomBar.Canvas ?? ?? 00 65 28 1F s:ZOOM_4X 16",
              "0F 00 p:ELaserMicView.DrawBottomBar.Text cpp:LaserMicZoom"};

}  // namespace
