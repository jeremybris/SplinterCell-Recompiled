// Mission statistics, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa): EPlayerStats.uc, and the places that count for it in
// EPattern.uc PlayerIdentified, SpetsnazPattern.uc, EBureaucratPattern.uc, EDogPattern.uc, EZoneAI.uc, EAIController.uc,
// EPawn.uc, EchelonLevelInfo.uc, EGameplayObject.uc, EBreakableGlass.uc, EDisposablePick.uc, EMedKit.uc and the P_ classes.
//
// It counts whether it is shown or not, and changes nothing of the game. What the guards notice is read from the labels their
// patterns jump to: each jump is a call of GotoPatternLabel or GotoPatternState. The numbers go into each save, and on to the
// next part of the mission through the profile's file, as every level is a new start of the program.
#include "mission_stats.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <vector>

#include "core/log.h"
#include "kernel/kernel.h"
#include "profile_file.h"

using namespace kernel;
using script::Frame;
using script::Get;
using script::Hook;
using script::Name;
using script::Ref;

namespace stats {

enhanced::Option mode{"HUD", "mission_statistics", "MISSION STATISTICS", {"OFF", "GHOST RATING", "STEALTH RATING"}, 1};

namespace {

struct Level {
    const char* map;
    int mission, part;
    bool last;
};
constexpr Level kLevels[] = {
    {"0_0_2_Training", 0, 0, false},          {"0_0_3_Training", 0, 1, true},
    {"1_1_0Tbilisi", 1, 0, false},            {"1_1_1Tbilisi", 1, 1, false},          {"1_1_2Tbilisi", 1, 2, true},
    {"1_2_1DefenseMinistry", 2, 0, false},    {"1_2_2DefenseMinistry", 2, 1, true},
    {"1_3_2CaspianOilRefinery", 3, 0, false}, {"1_3_3CaspianOilRefinery", 3, 1, true},
    {"2_1_0CIA", 4, 0, false},                {"2_1_1CIA", 4, 1, false},              {"2_1_2CIA", 4, 2, true},
    {"2_2_1_Kalinatek", 5, 0, false},         {"2_2_2_Kalinatek", 5, 1, false},       {"2_2_3_Kalinatek", 5, 2, true},
    {"4_1_1ChineseEmbassy", 6, 0, false},     {"4_1_2ChineseEmbassy", 6, 1, true},
    {"4_2_1_Abattoir", 7, 0, false},          {"4_2_2_Abattoir", 7, 1, true},
    {"4_3_0ChineseEmbassy", 8, 0, false},     {"4_3_1ChineseEmbassy", 8, 1, false},   {"4_3_2ChineseEmbassy", 8, 2, true},
    {"5_1_1_PresidentialPalace", 9, 0, false}, {"5_1_2_PresidentialPalace", 9, 1, true},
};

bool Same(const std::string& a, const char* b) { return a.size() == std::strlen(b) && !_strnicmp(a.c_str(), b, a.size()); }

const Level* Find(const std::string& map) {
    for (const Level& l : kLevels)
        if (Same(map, l.map)) return &l;
    return nullptr;
}

script::Store<Record> g_record{"stats", script::kSaved};
script::Store<Npc> g_npcs{"stats_npc", script::kSaved};
script::Store<uint8_t> g_groups{"stats_group", script::kSaved};  // of an EGroupAI: it knows of Sam
bool g_went_on = false;
bool g_turret = false;
int g_firing = 0;
float g_time = 0;  // since the level or the save began

std::vector<void (*)(Record&, int)>& Listeners() {
    static std::vector<void (*)(Record&, int)> v;
    return v;
}

// ---- Those whom the mission itself brings against Sam, or has him strike down

enum : uint8_t { kBlock = 1, kFound = 2, kKO = 4, kKill = 8, kNot = 16, kAll = kBlock | kFound | kKO };
struct Cast {
    const char* pattern;
    uint8_t first, last;  // of its Characters
    uint8_t marks;
};
constexpr Cast kCast[] = {
    {"P_0_0_3_TrainingT3_Hidebody06", 2, 2, kKO},
    {"P_0_0_3_TrainingT3_Keypad03", 2, 2, kKO},
    {"P_0_0_3_TrainingT3_Retinal04", 1, 1, kKO},
    {"P_0_0_3_Training_T3_Interrog_Conv", 1, 1, kKO},
    {"P_1_1_1_Tbilisi_DrunkTicker", 1, 1, kBlock},
    {"P_1_2_1DefMin_ColonelJob", 1, 1, kKO},
    {"P_1_2_1DefMin_HamletBehavior", 1, 1, kKO},
    {"P_1_2_1DefMin_HamletIntel", 1, 1, kKO},
    {"P_1_3_2OilRig_BridgeDudes", 2, 2, kNot},
    {"P_1_3_3OilRig_ChopperExplosion", 1, 4, kNot},
    {"P_1_3_3OilRig_PiotrInterrogation", 1, 1, kKO},
    {"P_1_3_3OilRig_PostHubTech", 1, 1, kKO},
    {"P_2_1_1_CIA_Comms", 3, 3, kKO},
    {"P_2_1_1_CIA_CpuRoomBackup", 1, 1, kKO},
    {"P_2_1_2_CIA_Comms", 2, 2, kKO},
    {"P_2_1_2_CIA_EndingP2", 3, 3, kKO},
    {"P_2_1_2_CIA_EndingP3", 1, 2, kKO},
    {"P_2_1_2_CIA_Levelpattern", 2, 2, kKO},
    {"P_2_1_2_CIA_Mitch_Is_Nuts", 1, 1, kKO},
    {"P_2_2_1_Ktech_DeadKeyTech", 4, 4, kKO},
    {"P_2_2_2_Ktech_BreakerRoomAmbush", 4, 4, kKO},
    {"P_2_2_2_Ktech_IvanAndMafioso", 1, 1, kKO},
    {"P_2_2_3_Ktech_OutroCinematic", 2, 3, kKO},
    {"P_2_2_3_Ktech_RoofAmbushB", 1, 3, kAll},
    {"P_2_2_3_Ktech_RoofAmbushC", 1, 3, kAll},
    {"P_4_2_1_Abt_HostageSquad", 1, 3, kFound | kKO},
    {"P_4_2_2_Abt_GrinkoAttack", 1, 1, kFound | kKO | kKill},
    {"P_4_2_2_Abt_GrinkoOffC1", 1, 1, kAll},
    {"P_4_2_2_Abt_GrinkoOffC2", 1, 1, kAll},
    {"P_4_2_2_Abt_GrinkoSquadA1", 1, 2, kAll},
    {"P_4_2_2_Abt_GrinkoSquadA2", 1, 1, kAll},
    {"P_4_2_2_Abt_TheHostage", 7, 8, kAll},
    {"P_4_3_1_BasementData", 1, 3, kAll},
    {"P_4_3_1_MainHallRetinalScanner", 2, 2, kKO},
    {"P_5_1_LambertComments", 2, 2, kKO},
    {"P_5_1_ObjAccessDone", 3, 3, kKO},
    {"P_5_2_LibraryAssault", 1, 4, kAll},
    {"P_5_2_NikoBehavior", 3, 9, kAll},
    {"P_5_2_NikoCrisCurtain", 4, 4, kFound | kKO | kKill},
    {"P_5_2_SamCantMove", 1, 1, kAll},
};

Ref PawnOf(Ref controller) { return controller ? Get<Ref>(controller, "Pawn") : 0; }
Ref Character(Ref pattern, int i) { return Get<Ref>(pattern, "Characters[" + std::to_string(i) + "]"); }

void MarkCast(Ref pattern) {
    const std::string name = script::PathOf(script::ClassOf(pattern));
    for (const Cast& c : kCast) {
        if (!Same(name, c.pattern)) continue;
        const int count = script::Count(pattern, "Characters");
        for (int i = c.first; i <= c.last && i < count; ++i) {
            const Ref pawn = PawnOf(Character(pattern, i));
            if (!pawn) continue;
            Npc& n = Of(pawn);
            n.block |= (c.marks & kBlock) != 0;
            n.found |= (c.marks & kFound) != 0;
            n.may_ko |= (c.marks & kKO) != 0;
            n.may_kill |= (c.marks & kKill) != 0;
            n.not_counted |= (c.marks & kNot) != 0;
        }
    }
}

struct CastHooks {
    CastHooks() {
        for (const Cast& c : kCast)
            Hook((std::string(c.pattern) + ".InitPattern").c_str(), [](Frame& f) {
                f.Original();
                MarkCast(f.self);
            });
    }
} g_cast_hooks;

// ---- What the others notice

bool g_landing = false;  // Sam comes down on someone's head: that one does not count as having seen him

void Identified(Ref pattern) {
    if (Now().complete) return;
    const Ref group = Get<Ref>(pattern, "Owner"), controller = Character(pattern, 1), pawn = PawnOf(controller);
    if (!group || !controller || g_groups[group]) return;
    if (pawn) {
        const Npc& n = Of(pawn);
        if (n.block || n.not_counted || g_landing) return;
        if (Get<bool>(pawn, "bIsDog"))  // the dog and its master are one
            if (const Ref master = Get<Ref>(controller, "Master"))
                if (const Ref other = Get<Ref>(master, "Controller.Group")) {
                    if (g_groups[other]) return;
                    g_groups[other] = 1;
                }
    }
    g_groups[group] = 1;
    Add(kIdentified);
}

void Found(Ref pattern) {
    const Ref body = Get<Ref>(pattern, "TriggerEvent.EventTarget");
    if (!body || !script::Has(body, "bIsPlayerPawn") || Get<bool>(body, "bIsPlayerPawn")) return;
    Npc& n = Of(body);
    if (n.found || n.not_counted) return;
    n.found = 1;
    Add(kBodyFound);
}

struct Jump {
    const char *state, *label;
};
constexpr Jump kGuard[] = {
    {"idle", "HearRicochet"}, {"idle", "SeePlayer"}, {"idle", "SeePlayerSurprised"}, {"idle", "TakeDamage"},
    {"idle", "SeeLiveGrenade"}, {"idle", "SeeJustDied"}, {"idle", "AttackPlayer"}, {"idle", "AttackPlayerSurprised"},
    {"idle", "AttackedFromUnknownLocation"},
    {"TakeCover", "SeePlayer"}, {"TakeCover", "SeePlayerSurprised"}, {"TakeCover", "AttackPlayer"},
    {"TakeCover", "AttackPlayerSurprised"}, {"TakeCover", "AttackedFromUnknownLocation"},
    {"Search", "HearRicochet"}, {"Search", "SeePlayerAgain"}, {"Search", "SeePlayerSurprised"}, {"Search", "TakeDamage"},
    {"Search", "SeeLiveGrenade"}, {"Search", "SeeJustDied"}, {"Search", "AttackPlayer"}, {"Search", "AttackPlayerSurprised"},
    {"Search", "AttackedFromUnknownLocation"},
    {"Attack", "TakeDamage"}, {"Attack", "AttackedFromUnknownLocation"}, {"Attack", "HearRicochet"}, {"Attack", "SeePlayer"},
    {"Attack", "AttackPlayer"}, {"Attack", "AttackPlayerSurprised"},
};
constexpr Jump kBureaucrat[] = {
    {"idle", "SeePlayer"}, {"idle", "SeePlayerSurprised"}, {"idle", "SeeLiveGrenade"}, {"idle", "HearRicochet"},
    {"idle", "TakeDamage"}, {"idle", "FirstTimeAlerted"},
    {"Search", "SeePlayer"}, {"Search", "TakeDamage"}, {"Search", "SeePlayerSurprised"}, {"Search", "HearRicochet"},
    {"Search", "FirstTimeAlerted"}, {"Hide", "TakeDamage"},
};
constexpr Jump kDog[] = {{"idle", "SeePlayer"}, {"Search", "SeePlayer"}, {"Wait", "SeePlayer"}};
constexpr Jump kBody[] = {
    {"idle", "SeeUnconsciousBody"}, {"idle", "SeeDeadBody"}, {"Search", "SeeUnconsciousBody"}, {"Search", "SeeDeadBody"},
};

template <size_t N>
bool In(const Jump (&list)[N], const std::string& state, const std::string& label) {
    return std::any_of(std::begin(list), std::end(list), [&](const Jump& j) { return Same(state, j.state) && Same(label, j.label); });
}

// the pattern goes to this label of this state
void Jumped(Ref pattern, const std::string& state, const std::string& label) {
    static Ref guard = 0, bureaucrat = 0, dog = 0;
    static bool looked = false;
    if (!looked) {
        looked = true;
        guard = script::Find("SpetsnazPattern"), bureaucrat = script::Find("EBureaucratPattern"), dog = script::Find("EDogPattern");
    }
    int kind = 0;
    constexpr uint32_t kSuper = 0x2C;  // of a class, state or function
    for (Ref c = script::ClassOf(pattern); c && !kind; c = R32(c + kSuper)) kind = c == guard ? 1 : c == bureaucrat ? 2 : c == dog ? 3 : 0;
    if (!kind) return;
    if (kind == 1 ? In(kGuard, state, label) : kind == 2 ? In(kBureaucrat, state, label) : In(kDog, state, label)) Identified(pattern);
    if (kind != 3 && In(kBody, state, label)) Found(pattern);
}

template <int kState>
void ToLabel(Frame& f) {
    static constexpr const char* kStates[] = {"idle", "Search", "Attack", "Hide", "Wait"};
    Jumped(f.self, kStates[kState], f.Get<Name>("Label").Text());
    f.Original();
}
// one for each state that has its own; TakeCover's goes to a label of Search
Hook g_labels[] = {
    {"SpetsnazPattern.idle.GotoPatternLabel", ToLabel<0>},      {"SpetsnazPattern.TakeCover.GotoPatternLabel", ToLabel<1>},
    {"SpetsnazPattern.Search.GotoPatternLabel", ToLabel<1>},    {"SpetsnazPattern.Attack.GotoPatternLabel", ToLabel<2>},
    {"EBureaucratPattern.idle.GotoPatternLabel", ToLabel<0>},   {"EBureaucratPattern.Search.GotoPatternLabel", ToLabel<1>},
    {"EBureaucratPattern.Hide.GotoPatternLabel", ToLabel<3>},   {"EDogPattern.idle.GotoPatternLabel", ToLabel<0>},
    {"EDogPattern.Search.GotoPatternLabel", ToLabel<1>},        {"EDogPattern.Wait.GotoPatternLabel", ToLabel<4>},
};
Hook g_state{"EPattern.GotoPatternState", [](Frame& f) {
    Jumped(f.self, f.Get<Name>("State").Text(), f.Get<Name>("JumpLabel").Text());
    f.Original();
}};

// EPlayerController.uc: Sam falls on someone
Hook g_fall{"EPlayerController.s_PlayerJumping.NotifyLanded", [](Frame& f) {
    const bool before = g_landing;
    g_landing = f.Get<Ref>("HitActor") != 0;
    f.Original();
    g_landing = before;
}};

// EZoneAI.uc: a zone is left, and bodies lying in it are found, which raises an alarm. As in the mod not for one that was found
// before, or that the mission laid there itself
Hook g_zone{"EZoneAI.ProcessZoning", [](Frame& f) {
    std::vector<Ref> open;
    std::vector<Ref> spared;
    for (const Ref pawn : script::Actors("EAIPawn")) {
        if (Get<bool>(pawn, "bBodyDetected")) continue;
        const Npc& n = Of(pawn);
        if (mode.On() && (n.found || n.not_counted)) {
            spared.push_back(pawn);
            script::Set(pawn, "bBodyDetected", true);
        } else {
            open.push_back(pawn);
        }
    }
    f.Original();
    for (const Ref pawn : spared) script::Set(pawn, "bBodyDetected", false);
    for (const Ref pawn : open) {
        if (!Get<bool>(pawn, "bBodyDetected")) continue;
        Npc& n = Of(pawn);
        if (n.found || n.not_counted) continue;
        n.found = 1;
        Add(kBodyFound);
    }
}};

// ESensor.uc: a camera sees a body
Hook g_camera{"ESensor.ProcessDetectedPawn", [](Frame& f) {
    const Ref body = Get<Ref>(f.self, "Target");
    const int before = script::Count(f.self, "DetectedActors");
    f.Original();
    if (!body || script::Count(f.self, "DetectedActors") <= before) return;
    if (!script::Has(body, "bIsPlayerPawn") || Get<bool>(body, "bIsPlayerPawn")) return;
    if (!Of(body).knocked && Get<int>(body, "Health") > 0) return;
    Npc& n = Of(body);
    if (n.found || n.not_counted) return;
    n.found = 1;
    Add(kBodyFound);
}};

Hook g_alarm{"EchelonLevelInfo.IncreaseAlarmStage", [](Frame& f) {
    const int before = Get<int>(f.self, "AlarmStage");
    f.Original();
    if (Get<int>(f.self, "AlarmStage") > before) Add(kAlarm);
}};

// ---- What is done to them

// the script kills or drops someone by itself
Hook g_killed{"EPattern.KillNPC", [](Frame& f) {
    if (const Ref pawn = PawnOf(Character(f.self, f.Get<int>("iIndex")))) Of(pawn).not_counted = 1;
    f.Original();
}};

void Uninjure(Npc& n, bool enemy) {
    if (n.injured) Add(enemy ? kEnemyInjured : kCivilianInjured, -1);
    n.injured = 0;
}

Hook g_out{"EAIController.s_Unconscious.BeginState", [](Frame& f) {
    const Ref pawn = Get<Ref>(f.self, "EPawn");
    if (pawn && (Get<bool>(pawn, "bKnockedByPlayer") || TurretFires())) {
        Npc& n = Of(pawn);
        if (!n.not_counted && !n.knocked && !n.dead) {
            const bool enemy = Enemy(pawn);
            n.knocked = 1;
            Add(n.may_ko ? (enemy ? kEnemyKORequired : kCivilianKORequired) : enemy ? kEnemyKO : kCivilianKO);
            Uninjure(n, enemy);
        }
    }
    f.Original();
}};

Hook g_dying{"EPawn.s_Dying.BeginState", [](Frame& f) {
    const Ref pawn = f.self;  // the original clears who did it
    if (!Get<bool>(pawn, "bIsPlayerPawn") && (Get<bool>(pawn, "bKilledByPlayer") || TurretFires())) {
        Npc& n = Of(pawn);
        if (!n.not_counted && !n.dead) {
            const bool enemy = Enemy(pawn);
            n.dead = 1;
            Add(n.may_kill ? (enemy ? kEnemyKilledRequired : kCivilianKilledRequired) : enemy ? kEnemyKilled : kCivilianKilled);
            Uninjure(n, enemy);
            if (n.knocked) Add(n.may_ko ? (enemy ? kEnemyKORequired : kCivilianKORequired) : enemy ? kEnemyKO : kCivilianKO, -1);
        }
    }
    f.Original();
}};

void Hurt(Frame& f) {
    const Ref by = f.Get<Ref>("instigatedBy"), pawn = f.self;
    const bool counts = by != pawn && BySam(by) && !Get<bool>(pawn, "bIsPlayerPawn") && Get<Ref>(pawn, "Controller");
    const int before = Get<int>(pawn, "Health");
    f.Original();
    if (!counts) return;
    const int health = Get<int>(pawn, "Health");
    if (health <= 0 || health >= before) return;
    Npc& n = Of(pawn);
    if (n.not_counted || n.injured || n.knocked) return;
    n.injured = 1;
    Add(Enemy(pawn) ? kEnemyInjured : kCivilianInjured);
}
Hook g_hurt{"EPawn.TakeDamage", Hurt}, g_hurt_sitting{"EPawn.s_Sitting.TakeDamage", Hurt};

// The level goes on behind the page of a mission that is complete: nobody takes that from Sam while it is read
Hook g_sam_hurt{"ESam.TakeDamage", [](Frame& f) {
    if (!Now().complete || !mode.On()) f.Original();
}};

Hook g_turret_fires{"ESensor.s_Alert.Tick", [](Frame& f) {
    constexpr int kEveryone = 4;  // its choice between friend and foe is off
    g_turret = Get<int>(f.self, "SensorDetectionType") == kEveryone;
    f.Original();
    g_turret = false;
}};

Hook g_talk{"ENpcZoneInteraction.s_NpcTalkInteraction.InitInteract", [](Frame& f) {
    const Ref by = f.Get<Ref>("Instigator"), npc = Get<Ref>(f.self, "Npc");
    if (by && npc && by == script::Player() && Get<Ref>(by, "m_AttackTarget") == npc && !Of(npc).interrogated &&
        script::Call(by, "GetStateName").Get<Name>() == Name("s_Grab")) {
        Of(npc).interrogated = 1;
        Add(kInterrogated);
    }
    f.Original();
}};

// ---- Things

void Fired(Frame& f) {
    if (!g_firing++) {
        Add(kBullets);
        const Ref weapon = Get<Ref>(f.self, "EPawn.HandItem");
        if (weapon && script::Call(weapon, "IsA", {Name("ETwoHandedWeapon")}).Get<bool>()) Now().main_gun = 1;
    }
    f.Original();
    --g_firing;
}
Hook g_fired[] = {
    {"EPlayerController.NotifyFiring", Fired},
    {"EPlayerController.s_FirstPersonTargeting.NotifyFiring", Fired},
    {"EPlayerController.s_RappellingTargeting.NotifyFiring", Fired},
    {"EPlayerController.s_HOHTargeting.NotifyFiring", Fired},
    {"EPlayerController.s_GrabTargeting.NotifyFiring", Fired},
    {"EPlayerController.s_SplitTargeting.NotifyFiring", Fired},
    {"EPlayerController.s_PlayerBTWTargeting.NotifyFiring", Fired},
};
Hook g_launched{"EMainGun.s_Selected.AltFire", [](Frame& f) {
    if (!Get<bool>(f.self, "bSniperMode") && Get<Ref>(f.self, "SecondaryAmmo") && Get<Ref>(f.self, "Controller") == script::Player()) Now().main_gun_other = 1;
    f.Original();
}};

Hook g_broken{"EGameplayObject.Destructed", [](Frame& f) {
    if (BySam(Get<Ref>(f.self, "Instigator")) && !script::Call(f.self, "IsA", {Name("EGameplayObjectPattern")}).Get<bool>())
        Add(script::Count(f.self, "ObjectLights") > 0 ? kLights : kObjects);
    f.Original();
}};

script::Store<uint8_t> g_panes{"stats_glass"};
Hook g_glass{"EBreakableGlass.TakeDamage", [](Frame& f) {
    f.Original();
    // it takes the instigator only when it breaks
    if (g_panes[f.self] || !BySam(Get<Ref>(f.self, "Instigator"))) return;
    g_panes[f.self] = 1;
    Add(kObjects);
}};

Hook g_picked{"EPickLockSystem.s_Picked.BeginState", [](Frame& f) {
    f.Original();
    Add(kLocksPicked);
}};
Hook g_burst{"EDisposablePick.PlaceOnDoor", [](Frame& f) {
    f.Original();
    Add(kLocksDestroyed);
}};

Hook g_medkit{"EMedKit.Select", [](Frame& f) {
    const Ref sam = script::PlayerPawn();
    const int before = Get<int>(sam, "Health");
    f.Original();
    if (Get<int>(sam, "Health") > before) Add(kMedkits);
}};

// ---- From level to level

std::string Text(const Record& r) {
    std::string s = script::MapName() + ";" + std::to_string(int(r.seconds)) + ";" + std::to_string(r.skipped) + std::to_string(r.cheated) +
                    std::to_string(r.main_gun) + std::to_string(r.main_gun_other);
    for (const int c : r.count) s += ";" + std::to_string(c);
    s += ";";
    for (const uint8_t p : r.pending) s += std::to_string(p) + ",";
    return s;
}

bool FromText(const std::string& s, std::string& map, Record& r) {
    std::vector<std::string> parts;
    for (size_t at = 0; at <= s.size();) {
        const size_t end = std::min(s.find(';', at), s.size());
        parts.push_back(s.substr(at, end - at));
        at = end + 1;
    }
    if (parts.size() != 3 + kCounters + 1 || parts[2].size() != 4) return false;
    map = parts[0];
    r = {};
    r.seconds = float(std::atoi(parts[1].c_str()));
    r.skipped = parts[2][0] == '1', r.cheated = parts[2][1] == '1', r.main_gun = parts[2][2] == '1', r.main_gun_other = parts[2][3] == '1';
    for (int i = 0; i < kCounters; ++i) r.count[i] = std::atoi(parts[3 + i].c_str());
    const char* p = parts.back().c_str();
    for (uint8_t& v : r.pending) {
        v = uint8_t(std::atoi(p));
        p = std::strchr(p, ',');
        if (!p) break;
        ++p;
    }
    return true;
}

void Leave() {
    if (Now().complete) return;
    profile_file::Set("run", Text(Now()));
    profile_file::Save();
}
Hook g_leave{"ELevelChange.Touch", [](Frame& f) {
    if (f.Get<Ref>("Other") && f.Get<Ref>("Other") == script::PlayerPawn()) Leave();
    f.Original();
}};
Hook g_leave_too{"EPattern.LevelChange", [](Frame& f) {
    Leave();
    f.Original();
}};

script::OnLevel g_level{[](bool from_save) {
    Record& r = g_record[0];
    g_time = 0;
    if (from_save) {
        if (!r.started) {  // a save from before there were statistics
            r = {};
            r.started = r.skipped = 1;
        }
        for (const Ref pattern : script::Actors("EPattern"))
            if (Get<bool>(pattern, "bInit")) MarkCast(pattern);
        LOGI("statistics: of the save, %s", Text(r).c_str());
        return;
    }
    const std::string map = script::MapName();
    g_went_on = profile_file::LevelOptions().find("TRAVELDATA=TRUE") != std::string::npos;
    std::string from;
    Record last;
    const bool known = FromText(profile_file::Get("run"), from, last);
    r = {};
    if (g_went_on && known && Mission(from) >= 0 && Mission(from) == Mission(map) && Part(map) == Part(from) + 1) r = last;
    else r.skipped = Part(map) > 0;
    r.started = 1;
    LOGR("statistics: %s, %s%s", map.c_str(), g_went_on ? "gone on" : "begun here", r.skipped ? ", parts before it were not played" : "");
}};

script::Tick g_tick{[](const script::Moment& m) {
    Record& r = g_record[0];
    if (!r.complete) r.seconds += m.seconds;
    // the two profile names that open everything. The mark is also there for the first
    // moment, until the profile has been read
    g_time += m.seconds;
    if (const Ref player = script::Player(); player && g_time > 3 && R32(player + 0x764) && (R32(player + 0x77C) & 3)) r.cheated = 1;
}};

void Complete() {
    Record& r = Now();
    if (r.complete) return;
    r.complete = 1;
    const std::string map = script::MapName();
    const int mission = Mission(map);
    profile_file::Set("run", "");
    LOGR("statistics: mission complete, ghost %d, stealth %d, %d s%s", Ghost(r), Stealth(r), int(r.seconds), r.skipped || r.cheated ? ", not recorded" : "");
    if (mission >= 0 && LastPart(map) && !r.skipped && !r.cheated) {
        const std::string n = "." + std::to_string(mission);
        profile_file::Set("ghost" + n, std::max(profile_file::Number("ghost" + n, -1000000), Ghost(r)));
        profile_file::Set("stealth" + n, std::max(profile_file::Number("stealth" + n, -1000000), Stealth(r)));
        const int best = profile_file::Number("time" + n);
        if (r.seconds >= 1 && (!best || int(r.seconds) < best)) profile_file::Set("time" + n, int(r.seconds));
        for (const auto run : Listeners()) run(r, mission);
    }
    profile_file::Save();
}
Hook g_end{"EPlayerController.EndMission", [](Frame& f) {
    const Ref player = f.self;
    const bool complete = f.Get<bool>("bMissionComplete") && Get<int>(player, "EPawn.Health") > 0;  // see mission_end.cpp
    const int before = Get<int>(player, "iGameOverMsg");
    f.Original();
    // a failure that came first stays one, and the game does not take this call then
    if (complete && (before == -1 || before == f.Get<int>("iFailureType"))) Complete();
}};

}  // namespace

Record& Now() { return g_record[0]; }

void Add(Counter what, int by) {
    Record& r = Now();
    if (r.complete) return;
    r.count[what] += by;
    if (by > 0) {
        static constexpr const char* kNames[] = {"identified", "body found", "alarm", "enemy knocked out", "enemy knocked out (required)", "enemy injured",
            "enemy killed", "enemy killed (required)", "civilian knocked out", "civilian knocked out (required)", "civilian injured", "civilian killed",
            "civilian killed (required)", "bullet", "light", "object", "lock picked", "lock destroyed", "medkit", "interrogated"};
        LOGI("statistics: %s %d", kNames[what], r.count[what]);
    }
}

int Stealth(const Record& r) {
    const auto& c = r.count;
    return 100 - 15 * c[kIdentified] - 15 * c[kBodyFound] - 20 * c[kAlarm] - 15 * c[kEnemyKilled] - 30 * c[kCivilianKilled];
}
int Ghost(const Record& r) { return Stealth(r) - 5 * (r.count[kEnemyKO] + r.count[kCivilianKO]) - 2 * r.count[kLocksDestroyed]; }

Npc& Of(Ref pawn) { return g_npcs[pawn]; }
bool Enemy(Ref pawn) { return Get<bool>(pawn, "bIsDog") || Get<bool>(pawn, "bHostile"); }
bool TurretFires() { return g_turret; }
bool BySam(Ref by) { return g_turret || (by && by == script::PlayerPawn()); }

int Mission(const std::string& map) {
    const Level* l = Find(map);
    return l ? l->mission : -1;
}
int Part(const std::string& map) {
    const Level* l = Find(map);
    return l ? l->part : 0;
}
bool LastPart(const std::string& map) {
    const Level* l = Find(map);
    return l && l->last;
}
const char* MissionName(int mission) {
    static constexpr const char* kNames[kMissions] = {"Training", "Police Station", "Defense Ministry", "Oil Refinery", "CIA HQ",
                                                      "Kalinatek", "Chinese Embassy", "Abattoir", "Chinese Embassy 2", "Presidential Palace"};
    return mission >= 0 && mission < kMissions ? kNames[mission] : "";
}
bool WentOn() { return g_went_on; }

WhenComplete::WhenComplete(void (*run)(Record&, int)) { Listeners().push_back(run); }

}  // namespace stats
