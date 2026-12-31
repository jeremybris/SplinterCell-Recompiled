// Faults of things in the world, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; the file and function with each).
#include <string>
#include <utility>
#include <vector>

#include "gadgets.h"

namespace {

using namespace gadgets;

// ---- EPlayerController.uc, DiscardPickup: what Sam drops with his back to a wall flew into the wall and could not be got at
// any more. Then it goes the other way
Native g_drop{"DropFromWall", [](Frame& f) {
    const Ref pawn = Get<Ref>(f.self, "EPawn");
    const bool wall = f.In("s_PlayerBTW") || f.In("s_PlayerBTWMove") || f.In("s_PlayerBTWPeek") || f.In("s_PlayerBTWTargeting");
    const Vector add = Call(pawn, "ToWorldDir", {Vector{wall ? -50.0f : 50.0f, 50, 0}}).Get<Vector>();
    Vector v = f.Get<Vector>("DropVel");
    v.x += add.x, v.y += add.y, v.z += add.z;
    f.Set("DropVel", v);
}};
Patch g_dropped{"EPlayerController.DiscardPickup", 
                "DF 00 p:EPlayerController.DiscardPickup.DropVel 19 01 p:EPlayerController.EPawn ?? ?? 0C 64 6B 23 00 00 48 42 00 00 48 42 00 00 00 "
                "00 16 16",
                "cpp:DropFromWall"};

// ---- EFlare.uc, HitFakeBackDrop: a flare thrown into the sky was gone, but its light, sparks and hiss stayed there
Hook g_sky{"EGameplayObject.HitFakeBackDrop", [](Frame& f) {
    if (unreal::IsA(f.self, "EFlare")) Call(f.self, "EndEvent");
    f.Original();
}};

// ---- EChemFlare.uc. TakeDamage: a shot or a bump put a chemical flare out for good
bool g_hit;
Hook g_damage{"EChemFlare.TakeDamage", [](Frame& f) {
    g_hit = true;
    f.Original();
    g_hit = false;
}};
Hook g_out{"EChemFlare.EndEvent", [](Frame& f) {
    if (g_hit) return;
    f.Original();
    Set(f.self, "HeatIntensity", 0.0f);
}};
// s_Selected.Use: it is warm while it glows, as the other flare
Hook g_light{"EChemFlare.s_Selected.Use", [](Frame& f) {
    const bool before = Get<bool>(f.self, "Used");
    f.Original();
    if (!before && Get<bool>(f.self, "Used")) Set(f.self, "HeatIntensity", 0.8f);
}};
// PostBeginPlay: cold until then
Hook g_cold{"EChemFlare.PostBeginPlay", [](Frame& f) {
    f.Original();
    if (!Get<bool>(f.self, "Used")) Set(f.self, "HeatIntensity", 0.0f);
}};
// s_Inventory.BeginState: one that still glows is not used up by going back into the bag
Hook g_bag{"EChemFlare.s_Inventory.BeginState", [](Frame& f) {
    const bool glows = Get<bool>(f.self, "Used") && Get<float>(f.self, "GlowTime") > 0;
    const float time = Get<float>(f.self, "GlowTime"), scale = Get<float>(f.self, "ScaleGlow");
    const int light = Get<int>(f.self, "LightType");
    const float heat = Get<float>(f.self, "HeatIntensity");
    f.Original();
    if (!glows) return;
    Set(f.self, "GlowTime", time);
    Set(f.self, "ScaleGlow", scale);
    Set(f.self, "LightType", light);
    Set(f.self, "HeatIntensity", heat);
}};

// ---- ELaptop.uc, Destructed: a laptop broken to pieces could still be used, and stood in the way
Hook g_laptop{"EGameplayObject.Destructed", [](Frame& f) {
    if (unreal::IsA(f.self, "ELaptop")) {
        Call(f.self, "ResetInteraction");
        Call(f.self, "SetCollision", {false, false, false});
    }
    f.Original();
}};

// ---- EGameplayObject.uc, ProcessDamage: a thing with an empty place among what it leaves behind when it is hit counted as
// changed, though nothing was to be seen, and guards noticed it. The code takes each entry out of the list as it is used, so
// what is left of the list is followed here
struct Damage {
    std::vector<bool> does;  // of each entry still in the list
};
std::vector<Damage> g_damages;  // one thing's damage can bring another's
Hook g_process{"EGameplayObject.ProcessDamage", [](Frame& f) {
    Damage d;
    for (int i = 0, n = Count(f.self, "SpawnableObjects"); i < n; ++i) {
        const std::string at = "SpawnableObjects[" + std::to_string(i) + "].";
        d.does.push_back(Get<Ref>(f.self, at + "SpawnClass") || Get<Ref>(f.self, at + "TriggerableActor"));
    }
    g_damages.push_back(std::move(d));
    f.Original();
    g_damages.pop_back();
}};
Native g_spawned{"SpawnedByDamage", [](Frame& f) {  // for: bObjectModifed = true, after each entry that was used
    if (g_damages.empty()) return;
    std::vector<bool>& does = g_damages.back().does;
    const bool taken = Count(f.self, "SpawnableObjects") < int(does.size());
    const size_t at = size_t(f.Get<int>("i") + (taken ? 1 : 0));
    if (at >= does.size()) return void(f.Set("bObjectModifed", true));
    if (does[at]) f.Set("bObjectModifed", true);
    if (taken) does.erase(does.begin() + std::ptrdiff_t(at));
}};
Patch g_modified{"EGameplayObject.ProcessDamage",
                 "14 2D 00 p:EGameplayObject.ProcessDamage.bObjectModifed 27 A5 00 p:EGameplayObject.ProcessDamage.i 16 06 @E3",
                 "cpp:SpawnedByDamage A5 00 p:EGameplayObject.ProcessDamage.i 16 06 @E3"};

}  // namespace
