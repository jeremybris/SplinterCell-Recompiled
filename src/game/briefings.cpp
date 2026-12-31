// Lambert's briefing waits until Sam has spoken with whom he meets first: Wilkes in Kalinatek, Frances in the Chinese Embassy.
// After P_2_2_1_Ktech_IntroCinematic.uc, P_4_1_1_CEmb_Lambert1.uc and P_4_1_1_CEmb_TempIntro.uc of Enhanced SC (MIT, (c) 2026
// Joshhhuaaa)
#include <cmath>

#include "common/enhanced.h"
#include "level_fix.h"
#include "unreal.h"

using namespace script;
using namespace level_fix;

namespace {

enhanced::Option g_option{"GAMEPLAY", "later_briefings", "BRIEFING AFTER THE FIRST TALK", true};

struct Meeting {
    const char *map, *pattern, *label, *goal;  // the briefing, and what it brings
    const char *cls, *name;                    // whom he meets
    const char *talk, *talked;                 // the talk and its flag for being over
    float far;                                 // Sam left without it
};
constexpr Meeting kMeetings[] = {
    {"2_2_1_Kalinatek", "P_2_2_1_Ktech_Communications", "MapStartLambertCom", "Infiltrate", "EWilkes", "EWilkes0",
     "P_2_2_1_Ktech_IntroCinematic", "PlayIntroOnce", 600},
    {"4_1_1ChineseEmbassy", "P_4_1_1_CEmb_Lambert1", "MissionGoals", "4_1_1", "EFrances", "EFrances0", nullptr, nullptr, 1000},
};

const Meeting* Here() {
    for (const Meeting& m : kMeetings)
        if (OnMap(m.map)) return &m;
    return nullptr;
}

const Meeting* g_here = nullptr;
bool g_now = false;             // our own start of it
Store<int> g_put_off{"briefing_put_off", kSaved};  // of the briefing's pattern
float g_wait = 0;
bool g_loaded = false;  // out of a save: the goal tells then, should the kept value be lost

bool Later(Ref p) {
    if (g_now || !g_option.On()) return false;
    g_here = Here();
    if (!g_here || Goal(g_here->goal) || Down(Named(g_here->cls, g_here->name))) return false;
    g_put_off[p] = 1;
    // the man in the alley goes his way meanwhile, as after the briefing
    if (!g_here->talk) Call(p, "SendPatternEvent", {Name("Group345"), Name("ECSWaitingA")});
    return true;
}
OnJump g_kalinatek{"P_2_2_1_Ktech_Communications", "MapStartLambertCom", Later};
OnJump g_embassy{"P_4_1_1_CEmb_Lambert1", "MissionGoals", Later};

void Brief(Ref p) {
    g_put_off[p] = 0;
    g_now = true;
    Jump(p, g_here->label);
    g_now = false;
}

Tick g_tick{[](const Moment& m) {
    if (!g_here || (g_wait -= m.seconds) > 0) return;
    g_wait = 0.25f;
    for (const Ref p : Actors(g_here->pattern)) {
        const int* const off = g_put_off.Find(p);
        if ((!off || !*off) && (!g_loaded || Goal(g_here->goal) || CodeAt(p) >= 0)) continue;
        const Ref friend_ = Named(g_here->cls, g_here->name);
        if (Get<int>(Player(), "iGameOverMsg", -1) != -1) return;
        bool now = !g_option.On() || Down(friend_);
        if (!now && g_here->talk)
            for (const Ref t : Actors(g_here->talk)) now |= Get<int>(t, g_here->talked) != 0;
        if (!now) {
            const Vector a = Get<Vector>(friend_, "Location"), b = Get<Vector>(PlayerPawn(), "Location");
            now = std::hypot(a.x - b.x, a.y - b.y, a.z - b.z) > g_here->far;
        }
        if (now) Brief(p);
    }
}};

// and is not sent once more when the briefing ends
Hook g_alley{"EPattern.SendPatternEvent", [](Frame& f) {
                 const bool again = f.Get<Name>("JumpLabel") == Name("ECSWaitingA") && CodeAt(f.self) >= 0 && g_put_off.Find(f.self);
                 if (!again) f.Original();
             }};

// inside the building before Lambert was done: his speech goes on, the goal is done
OnJump g_inside{"P_2_2_1_Ktech_Communications", "InfiltrateDone", [](Ref p) {
                    const int at = CodeAt(p);
                    if (at < 0 || at >= 0x41C || !g_option.On()) return false;
                    Call(p, "GoalCompleted", {Name("Infiltrate")});
                    return true;
                }};

OnLevel g_level{[](bool from_save) {
    g_here = Here();
    g_loaded = from_save;
}};

}  // namespace
