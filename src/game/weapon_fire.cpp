// The SC-20K's rate of fire, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa):
//  - the scope fires single shots and left the rifle at that; the rate chosen before is back when it is lowered
//    (ESniperGun.uc, SetSniperMode)
//  - bursts of three, which early versions of the game had, between single and automatic (EMainGun.uc, SwitchROF and
//    IsROFModeAvailable; EWeapon.uc, s_Firing; EQInvHUD.uc, DrawRateOfFire)
#include "common/enhanced.h"
#include "hud_shown.h"
#include "script.h"

namespace {

using script::Get;
using script::Ref;

enum Rate { kSingle, kBurst, kAutomatic };
enhanced::Option g_burst{"WEAPONS", "burst_fire", "SC-20K BURST FIRE", true};

struct Before {
    int rate = -1;  // before the scope, -1 while it is down
};
script::Store<Before> g_before{"scope_rate", script::kSaved};

script::Hook g_scope{"ESniperGun.SetSniperMode", [](script::Frame& f) {
    const bool on = f.Get<bool>("bIsSniping");
    Before& before = g_before[f.self];
    if (on && before.rate < 0) before.rate = Get<int>(f.self, "eROFMode");
    f.Original();
    if (!on && before.rate >= 0) {
        script::Set(f.self, "eROFMode", before.rate);
        before.rate = -1;
    }
}};

script::Hook g_next{"EMainGun.SwitchROF", [](script::Frame& f) {
    if (!g_burst.On()) return f.Original();
    const bool can = !Get<bool>(f.self, "bSniperMode");
    if (can) script::Set(f.self, "eROFMode", (Get<int>(f.self, "eROFMode") + 1) % 3);
    f.Return(can);
}};

script::Hook g_available{"EMainGun.IsROFModeAvailable", [](script::Frame& f) {
    f.Original();
    if (f.Get<int>("rof") == kBurst && g_burst.On()) f.Return(true);
}};

// The game counts a burst's bullets, but has no sound for it. The automatic one runs until s_Firing ends it.
bool Rifle(Ref o) { return o && script::Call(o, "IsA", {script::Name("EMainGun")}).Get<bool>(); }
script::Hook g_sound{"EWeapon.s_Firing.BeginState", [](script::Frame& f) {
    if (Get<int>(f.self, "eROFMode") == kBurst && Get<int>(f.self, "ClipAmmo") > 0 && Rifle(f.self))
        script::Call(f.self, "PlaySound", {Get<Ref>(f.self, "FireAutomaticSound"), 0});
    f.Original();
}};

// turned off while the rifle is at it
script::Tick g_off{[](const script::Moment&) {
    if (g_burst.On()) return;
    const Ref gun = Get<Ref>(script::Player(), "MainGun");
    if (!gun) return;
    if (Get<int>(gun, "eROFMode") == kBurst) script::Set(gun, "eROFMode", int(kAutomatic));
    if (Before* b = g_before.Find(gun); b && b->rate == kBurst) b->rate = kAutomatic;
}};

// three bullets between the one and the five
script::Hook g_draw{"EQInvHUD.DrawRateOfFire", [](script::Frame& f) {
    f.Original();
    const Ref gun = script::Call(Get<Ref>(f.self, "PCInventory"), "GetSelectedItem").Get<Ref>();
    if (!g_burst.On() || !Rifle(gun) || !hud::Shown(hud::Part::Items)) return;
    const Ref canvas = f.Get<Ref>("Canvas"), textures = Get<Ref>(f.self, "ELevel.TGAME");
    const float x = float(640 - Get<int>(f.self, "eGame.HUD_OFFSET_X") - 96), y = float(480 - Get<int>(f.self, "eGame.HUD_OFFSET_Y") - 25 - 4);
    if (!canvas || !textures) return;
    script::Set(canvas, "DrawColor.A", Get<int>(gun, "eROFMode") == kBurst ? 153 : 77);
    script::Set(canvas, "Style", 5);
    for (int i = 0; i < 3; ++i) {
        script::Call(canvas, "SetPos", {x + 30 + 5 * i, y + 8});
        script::Call(textures, "DrawTileFromManager", {canvas, Get<int>(textures, "qi_fire"), 5.0f, 8.0f, 0.0f, 0.0f, 5.0f, 8.0f});
    }
    script::Set(canvas, "Style", 1);
}};

}  // namespace
