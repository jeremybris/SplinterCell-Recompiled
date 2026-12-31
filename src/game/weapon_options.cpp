// Small options of the weapons and gadgets, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa)
#include <algorithm>
#include <cmath>
#include <vector>

#include "common/enhanced.h"
#include "profile_mode.h"
#include "script.h"

namespace {

using script::Get;
using script::Ref;

// ---- The FN7 as accurate as on the PlayStation 2 (EHandGun.uc, AddedToInventory)

enhanced::Option g_ps2{"WEAPONS", "ps2_pistol_accuracy", "PS2 PISTOL ACCURACY", false};

script::Tick g_pistol{[](const script::Moment&) {
    const Ref gun = Get<Ref>(script::Player(), "HandGun");
    if (!gun) return;
    constexpr float kMoving = 3.33f, kStanding = 0.33f;
    const bool is = std::abs(Get<float>(gun, "AccuracyBase") - kStanding) < 0.001f;
    if (g_ps2.On() == is) return;
    for (const char* name : {"AccuracyMovementModifier", "AccuracyBase"}) {
        float v = name[8] == 'M' ? kMoving : kStanding;
        if (!g_ps2.On() && !script::Read(script::LookDefault(script::ClassOf(gun), name), v)) return;
        script::Set(gun, name, v);
    }
}};

// ---- Wall mines go off sooner, before one has run past them (EWallMine.uc, PostBeginPlay)

enhanced::Option g_mine{"GADGETS", "wall_mine_delay", "WALL MINE DELAY", {"1.75 SECONDS", "0.5 SECONDS", "NONE"}, 0};

script::Hook g_warned{"EWallMine.s_Activated.BeginState", [](script::Frame& f) {
    f.Original();
    float delay = 1.75f;
    script::Read(script::LookDefault(script::ClassOf(f.self), "ExplosionDelay"), delay);
    if (g_mine.Value()) delay = g_mine.Value() == 1 ? 0.5f : 0.0f;
    if (profile_mode::Elite()) delay = std::min(delay, 0.5f);  // elite.cpp
    script::Set(f.self, "ExplosionDelay", delay);  // read after this
}};

// ---- Gadgets hurt as much on Hard, where everyone but Sam has half as much health again (EGameplayObject.uc, Explode;
// EConeDamageEmitter.uc, ESmokeGrenade.uc and ESmokeNPCGrenade.uc, Timer). Sam has less there, and is hurt as before.

enhanced::Option g_scale{"GADGETS", "gadget_damage_on_hard", "FULL GADGET DAMAGE ON HARD", true};
int g_gadget = 0;  // inside one of these

void Gadget(script::Frame& f) {
    ++g_gadget;
    f.Original();
    --g_gadget;
}
script::Hook g_explode{"EGameplayObject.Explode", Gadget};
script::Hook g_cone{"EConeDamageEmitter.s_RayTracing.Timer", Gadget};
script::Hook g_smoke{"ESmokeGrenade.s_Flying.Timer", Gadget};
script::Hook g_npc_smoke{"ESmokeNPCGrenade.s_Flying.Timer", Gadget};

script::Hook g_hurt{"EPawn.TakeDamage", [](script::Frame& f) {
    if (g_gadget && g_scale.On() && f.self != script::PlayerPawn() && Get<int>(script::Player(), "playerInfo.Difficulty") > 0)
        f.Set("Damage", f.Get<int>("Damage") * 3 / 2);
    f.Original();
}};

// ---- Shell cases stay where they fall; past a number the oldest goes (EchelonLevelInfo.uc, MAX_SHELL_CASES)

enhanced::Option g_keep{"WEAPONS", "shell_cases", "SHELL CASES KEPT", {"FOR 3 SECONDS", "50", "100", "250", "500"}, 4};
constexpr int kKept[] = {0, 50, 100, 250, 500};
script::Store<int> g_order{"shell_case", script::kSaved};  // counted from 1

script::Hook g_shell{"EShellCase.PostBeginPlay", [](script::Frame& f) {
    f.Original();
    const int limit = kKept[g_keep.Value()];
    if (!limit) return;
    script::Set(f.self, "LifeSpan", 0.0f);
    std::vector<std::pair<int, Ref>> lying;
    int last = 0;
    for (const Ref o : script::Actors("EShellCase"))
        if (const int* n = g_order.Find(o); n && *n) lying.push_back({*n, o}), last = std::max(last, *n);
    g_order[f.self] = last + 1;
    if (int(lying.size()) < limit) return;
    std::sort(lying.begin(), lying.end());
    for (size_t i = 0; i + size_t(limit) <= lying.size(); ++i) script::Call(lying[i].second, "Destroy");
}};

script::Tick g_shells_off{[](const script::Moment&) {
    static int was = g_keep.Value();
    if (was == g_keep.Value()) return;
    was = g_keep.Value();
    if (!was)
        for (const Ref o : script::Actors("EShellCase"))
            if (g_order.Find(o)) script::Set(o, "LifeSpan", 3.0f);
}};

}  // namespace
