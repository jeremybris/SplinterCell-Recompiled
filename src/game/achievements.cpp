// The achievements of Enhanced SC (MIT, (c) 2026 Joshhhuaaa): EAchievement.uc and the places that count for it, with the numbers of
// src/features/achievement_table.hpp. A notice in the game's own drawing says when one is reached, and the pause menu's page of
// the statistics lists them. They belong to the profile, in its .esc; nothing leaves this computer.
//
// What was counted in a mission becomes the profile's when the mission is complete, as there: until then it goes with the saves,
// so that loading one takes it back. Not here: two missions this disc does not have, and one for the mod's whistle.
#include "achievements.h"

#include <algorithm>
#include <chrono>
#include <deque>
#include <string>
#include <vector>

#include "common/enhanced.h"
#include "core/log.h"
#include "menu.h"
#include "mission_stats.h"
#include "profile_file.h"
#include "profile_mode.h"
#include "script.h"

using namespace kernel;
using namespace menu_ui;
using script::Get;
using script::Hook;
using script::Name;
using script::Ref;

namespace {

enhanced::Option g_on{"GAMEPLAY", "achievements", "ACHIEVEMENTS", true};
enhanced::Option g_notices{"GAMEPLAY", "achievement_notices", "ACHIEVEMENT NOTICES", true};

struct Achievement {
    const char *name, *text;
    int goal;
};
constexpr Achievement kList[stats::kAchievements] = {
    {"Echelon Elite", "Complete the game with Elite and Permadeath.", 1},  // 0 EchelonElite
    {"Splinter Cell", "Achieve a 100% Ghost Rating in all missions.", 1},  // 1 SplinterCell
    {"Stealth Operative", "Complete all missions without raising an alarm even once.", 1},  // 2 StealthOperative
    {"Passive Aggression", "Complete the game with no more than 3 killed per mission.", 1},  // 3 PassiveAggression
    {"Echelon Mercenary", "Complete the game on Hard difficulty.", 1},  // 4 EchelonMercenary
    {"Immune", "Complete the game without using any medkits.", 1},  // 5 Immune
    {"Echelon Recruit", "Complete the game on Normal difficulty.", 1},  // 6 EchelonRecruit
    {"Urban Legend", "Complete the game without dying more than 5 times.", 1},  // 7 UrbanLegend
    {"Enforcement", "Complete the Police Station mission.", 1},  // 8 Enforcement
    {"Expendable", "Complete the Defense Ministry mission.", 1},  // 9 Expendable
    {"Tycoon", "Complete the Oil Refinery mission.", 1},  // 10 Tycoon
    {"Secret Service", "Complete the CIA Headquarters mission.", 1},  // 11 SecretService
    {"Tech Wars", "Complete the Kalinatek mission.", 1},  // 12 TechWars
    {"Power Struggle", "Complete the Chinese Embassy mission.", 1},  // 13 PowerStruggle
    {"Secured Assets", "Complete the Abattoir mission.", 1},  // 14 SecuredAssets
    {"Re-Run", "Complete the second Chinese Embassy mission.", 1},  // 15 ReRun
    {"Sealed Fate", "Complete the Presidential Palace mission.", 1},  // 16 SealedFate
    {},  // 17 UnfinishedBusiness: not here
    {},  // 18 OutToSea: not here
    {"Field Agent", "Pick the locks on 25 doors.", 25},  // 19 FieldAgent
    {"Cyber Warfare", "Collect data sticks from 47 computer terminals.", 47},  // 20 CyberWarfare
    {"Adrenaline Rush", "Put down 10 enemies on their way to the alarm.", 10},  // 21 AdrenalineRush
    {"Pinpoint Specialist", "Get 25 headshots.", 25},  // 22 PinpointSpecialist
    {"Fatal Embrace", "Perform 100 captures.", 100},  // 23 FatalEmbrace
    {"Surgical Strike", "Take out 13 opponents by jumping on them from above.", 13},  // 24 SurgicalStrike
    {"Afterwinds", "Kill 11 enemies with grenades.", 11},  // 25 Afterwinds
    {"Nightlife", "Destroy 25 lights.", 25},  // 26 Nightlife
    {"Privacy Matters", "Destroy 25 security cameras.", 25},  // 27 PrivacyMatters
    {"Friendly Chats", "Interrogate 5 victims.", 5},  // 28 FriendlyChats
    {"Collector", "Disarm 15 wall mines.", 15},  // 29 Collector
    {"Inhuman Menace", "Deactivate 10 turrets.", 10},  // 30 InhumanMenace
    {"Quick Draw", "Complete the Kalinatek mission using only the 5.7mm Pistol.", 1},  // 31 QuickDraw
    {"Charged Up", "Take out 10 enemies using the Sticky Shocker.", 10},  // 32 ChargedUp
    {"Knock Knock", "Peek under 10 doors.", 10},  // 33 KnockKnock
    {"Over Here", "Capture 10 enemies investigating disturbances.", 10},  // 34 OverHere
    {"Passing Through", "Complete the Training mission without failing.", 1},  // 35 PassingThrough
    {"Peace Stalker", "Complete the Police Station mission without firing a bullet.", 1},  // 36 PeaceStalker
    {"Active Duty", "Complete the Training mission.", 1},  // 37 ActiveDuty
    {"Non-Existent Target", "Complete the Oil Refinery mission without losing health.", 1},  // 38 NonExistantTarget
    {"Data Hacker", "Collect 50 data sticks.", 50},  // 39 DataHacker
    {"Samaritan", "Complete the game without dying.", 1},  // 40 Samaritan
    {"Veteran", "Complete the game on Elite difficulty.", 1},  // 41 Veteran
    {"Five-seveN", "Complete the game without firing the SC-20K's bullets.", 1},  // 42 FiveSeveN
    {"Ghosts Don't Die", "Complete the game without dying more than 3 times.", 1},  // 43 GhostsDontDie
    {},  // 44 BootCall: not here
    {"Sleep Overs", "Put enemies down in a mission and have none of them found.", 1},  // 45 SleepOvers
    {"Execution", "Kill 10 enemies in a row without dying.", 10},  // 46 Execution
    {"Dark Instance", "Destroy 50 lights.", 50},  // 47 DarkInstance
    {"Live on the Edge", "Complete a mission after 3 alarms (2 on Elite).", 1},  // 48 LiveOnTheEdge
    {"Surprise", "Grab 10 enemies as soon as they switch on the lights.", 10},  // 49 Surprise
    {"Safe and Secure", "Look under 13 doors in all 3 vision modes, then open them.", 13},  // 50 SafeAndSecure
    {"You Can't See Me", "Bypass 5 security cameras by jamming them.", 5},  // 51 YouCantSeeMe
    {"Exponential Heat", "Deactivate 5 turrets.", 5},  // 52 ExponentialHeat
    {"One Shot", "Take out 10 enemies with headshots in Sniper mode.", 10},  // 53 Oneshot
    {"One Kill", "Kill 50 enemies with a single headshot.", 50},  // 54 Onekill
    {"In-House Medic", "Use 10 medkits.", 10},  // 55 InhouseMedic
    {"Greater Good", "Achieve a 100% Stealth Rating in all missions.", 1},  // 56 GreaterGood
    {"Art of Unseen", "Complete a mission without being detected.", 1},  // 57 ArtofUnseen
    {"Heat Waves", "Snipe 10 enemies in Thermal Vision.", 10},  // 58 HeatWaves
    {"Unsung Hero", "Help the dying technician in the Kalinatek mission.", 1},  // 59 UnsungHero
};
enum Id {
    kEchelonElite, kSplinterCell, kStealthOperative, kPassiveAggression, kEchelonMercenary, kImmune, kEchelonRecruit, kUrbanLegend,
    kEnforcement, kFieldAgent = 19, kCyberWarfare, kAdrenalineRush, kPinpoint, kFatalEmbrace, kSurgicalStrike, kAfterwinds, kNightlife,
    kPrivacyMatters, kFriendlyChats, kCollector, kInhumanMenace, kQuickDraw, kChargedUp, kKnockKnock, kOverHere, kPassingThrough,
    kPeaceStalker, kActiveDuty, kNonExistentTarget, kDataHacker, kSamaritan, kVeteran, kFiveSeveN, kGhostsDontDie, kBootCall,
    kSleepOvers, kExecution, kDarkInstance, kLiveOnTheEdge, kSurprise, kSafeAndSecure, kYouCantSeeMe, kExponentialHeat, kOneShot,
    kOneKill, kInHouseMedic, kGreaterGood, kArtOfUnseen, kHeatWaves, kUnsungHero
};
static_assert(kUnsungHero == stats::kAchievements - 1);
constexpr int kAllMissions = 0x3FE;  // without the training

std::string Key(const char* what, int id) { return what + std::to_string(id); }
bool Unlocked(int id) { return profile_file::Number(Key("won.", id)) != 0; }
int Progress(int id) { return profile_file::Number(Key("got.", id)); }

std::deque<int> g_queue;  // notices to come
float g_shown = 0;        // seconds of the first

int g_execution = 0;  // killed since the last death or start: not kept, as in the mod

int Count(int id) { return id == kExecution ? g_execution : Progress(id) + stats::Now().pending[id]; }

void Unlock(int id) {
    if (!g_on.On() || stats::Now().cheated || Unlocked(id)) return;
    profile_file::Set(Key("won.", id), 1);
    profile_file::Set(Key("got.", id), "");
    stats::Now().pending[id] = 0;
    profile_file::Save();
    if (g_notices.On()) g_queue.push_back(id);
    LOGR("achievement: %s", kList[id].name);
}

void StepUp(int id) {
    stats::Record& r = stats::Now();
    if (!g_on.On() || r.cheated || r.complete || Unlocked(id)) return;
    if (id == kExecution) ++g_execution;
    else if (r.pending[id] < 255) ++r.pending[id];
    LOGI("achievement: %s %d of %d", kList[id].name, Count(id), kList[id].goal);
    if (Count(id) >= kList[id].goal) Unlock(id);
}

bool Training() { return stats::Mission(script::MapName()) == 0; }
bool State(Ref object, const char* state) { return object && script::Call(object, "GetStateName").Get<Name>() == Name(state); }
Ref Controller(Ref pawn) { return pawn ? Get<Ref>(pawn, "Controller") : 0; }
bool IsPlayer(Ref controller) { return controller && controller == script::Player(); }

// ---- Those Sam meets

struct Seen {  // of a guard's controller, of a door, a camera or a thing of the map
    bool to_alarm, stopped, shocked;
    bool peeked, normal, night, thermal, secure;
    bool counted;
};
script::Store<Seen> g_seen{"achievements"};

Hook g_grabbed{"EAIController.s_Grabbed.BeginState", [](script::Frame& f) {
    f.Original();
    StepUp(kFatalEmbrace);
}};
Hook g_grab{"EPlayerController.s_Grab.BeginState", [](script::Frame& f) {
    if (!Get<bool>(f.self, "m_GrabTargeting"))
        if (const Ref other = Controller(Get<Ref>(f.self, "m_AttackTarget"))) {
            if (State(other, "s_Investigate")) StepUp(kOverHere);
            if (State(other, "s_SwitchObject")) StepUp(kSurprise);
        }
    f.Original();
}};

Hook g_to_alarm{"EAlarmInteraction.InitInteract", [](script::Frame& f) {
    f.Original();
    const Ref by = f.Get<Ref>("Instigator");
    if (by && !IsPlayer(by)) g_seen[by].to_alarm = true;
}};
Hook g_at_alarm{"EAIController.s_AlarmSwitch.EndState", [](script::Frame& f) {
    f.Original();
    if (!Get<Ref>(f.self, "Pawn") || Get<int>(f.self, "Pawn.Health") > 0) g_seen[f.self].to_alarm = false;
}};
void Down(script::Frame& f) {
    Seen& s = g_seen[f.self];
    if (s.to_alarm && !s.stopped) {
        s.stopped = true;
        StepUp(kAdrenalineRush);
    }
    f.Original();
}
Hook g_down{"EAIController.s_Unconscious.BeginState", Down}, g_dead{"EAIController.s_Dead.BeginState", Down};

bool g_grenade = false;
Hook g_explode{"EGameplayObject.Explode", [](script::Frame& f) {
    const bool before = g_grenade;
    g_grenade = script::Call(f.self, "IsA", {Name("EFragGrenade")}).Get<bool>();
    f.Original();
    g_grenade = before;
}};

void Hurt(script::Frame& f) {
    const Ref by = f.Get<Ref>("instigatedBy"), pawn = f.self, other = Controller(pawn);
    const bool enemy = other && !IsPlayer(other) && Get<bool>(pawn, "bHostile");
    const bool before = enemy && Get<int>(pawn, "Health") > 0 && !State(pawn, "s_Unconscious");
    const script::Vector at = f.Get<script::Vector>("HitLocation");
    const bool sam = by && by == script::PlayerPawn();
    const bool sniping = sam && State(script::Player(), "s_PlayerSniping");
    const Ref type = f.Get<Ref>("DamageType");  // none for a bullet
    f.Original();
    if (!before) return;
    // the head is known only after the original has worked it out
    if (!type && (at.x || at.y || at.z) && f.Get<int>("PillTag") == 1) {
        StepUp(kPinpoint);
        StepUp(kOneKill);
        if (sniping) StepUp(kOneShot);
    }
    constexpr int kThermal = 10;
    if (sniping && Get<int>(pawn, "Health") <= 0 && Get<int>(script::Player(), "Goggle.CurrentMode") == kThermal) StepUp(kHeatWaves);
}
Hook g_hurt{"EPawn.TakeDamage", Hurt};

Hook g_shocked{"EPawn.Electrocuted", [](script::Frame& f) {
    if (const Ref other = Controller(f.self); other && !IsPlayer(other) && Get<bool>(f.self, "bHostile") && !g_seen[other].shocked) {
        g_seen[other].shocked = true;
        StepUp(kChargedUp);
    }
    f.Original();
}};

Hook g_died{"EPawn.DiedE", [](script::Frame& f) {
    const Ref other = Controller(f.self);
    if (other && !IsPlayer(other) && IsPlayer(f.Get<Ref>("Killer")) && !Get<bool>(f.self, "bKeepNPCAlive") && Get<Ref>(other, "Enemy") &&
        Get<bool>(f.self, "bHostile") && !Get<bool>(script::Player(), "bStopInput")) {
        StepUp(kExecution);
        if (g_grenade) StepUp(kAfterwinds);
    }
    f.Original();
}};

Hook g_fall{"EPlayerController.s_PlayerJumping.NotifyLanded", [](script::Frame& f) {
    const Ref other = f.Get<Ref>("HitActor");
    const bool someone = other && script::Call(other, "IsA", {Name("EPawn")}).Get<bool>();
    f.Original();
    if (someone) StepUp(kSurgicalStrike);
}};

// ---- Things

Hook g_broken{"EGameplayObject.Destructed", [](script::Frame& f) {
    if (stats::BySam(Get<Ref>(f.self, "Instigator")) && script::Count(f.self, "ObjectLights") > 0) {
        StepUp(kNightlife);
        StepUp(kDarkInstance);
    }
    f.Original();
}};
Hook g_camera{"EBaseCam.s_Destructed.BeginState", [](script::Frame& f) {
    f.Original();
    if (stats::BySam(Get<Ref>(f.self, "Instigator"))) StepUp(kPrivacyMatters);
}};
Hook g_jam{"ECameraJammer.Jam", [](script::Frame& f) {
    f.Original();
    const Ref camera = f.Get<Ref>("Cam");
    if (!camera || g_seen[camera].counted) return;
    g_seen[camera].counted = true;
    StepUp(kYouCantSeeMe);
}};

int g_sticks = -1;  // counted while Sam works at a computer or takes a satchel
Hook g_stick{"EMemoryStick.NotifyPickup", [](script::Frame& f) {
    if (g_sticks >= 0) ++g_sticks;
    f.Original();
}};
template <bool kComputer>
void Sticks(script::Frame& f) {
    const bool player = IsPlayer(f.Get<Ref>("Instigator"));
    g_sticks = 0;
    f.Original();
    const int found = g_sticks;
    g_sticks = -1;
    if (!player || !found) return;
    if (kComputer) StepUp(kCyberWarfare);
    StepUp(kDataHacker);
}
Hook g_computer{"EComputerInteraction.PostInteract", Sticks<true>}, g_satchel{"ESatchel.NotifyPickup", Sticks<false>};

// not a Hook on its Tick, which optic_cable.cpp replaces
script::Tick g_cable_tick{[](const script::Moment& m) {
    const Ref player = script::Player(), cable = player && !m.paused && State(player, "s_OpticCable") ? Get<Ref>(player, "EPawn.HandItem") : 0;
    const Ref door = cable && State(cable, "s_Sneaking") ? Get<Ref>(cable, "Door") : 0;
    if (!door) return;
    const int mode = Get<int>(player, "Goggle.CurrentMode");
    for (const Ref d : {door, Get<Ref>(door, "LinkedDoor")})
        if (d) (mode == 10 ? g_seen[d].thermal : mode == 11 ? g_seen[d].night : g_seen[d].normal) = true;
}};
Hook g_cable{"EOpticCable.s_Sneaking.EndState", [](script::Frame& f) {
    const Ref door = Get<Ref>(f.self, "Door"), linked = door ? Get<Ref>(door, "LinkedDoor") : 0;
    f.Original();
    if (!door || g_seen[door].peeked || (linked && g_seen[linked].peeked)) return;
    g_seen[door].peeked = true;
    if (linked) g_seen[linked].peeked = true;
    StepUp(kKnockKnock);
}};
Hook g_opened{"EDoorInteraction.InitInteract", [](script::Frame& f) {
    f.Original();
    // a door is opened: the box has the lock pick and the cable for it too (doors.cpp)
    const Ref door = Get<Ref>(f.self, "MyDoor"), by = f.Get<Ref>("Instigator");
    if (!IsPlayer(by) || !(State(by, "s_OpenDoor") || State(by, "s_OpenDoorStealth"))) return;
    if (const Seen* s = door ? g_seen.Find(door) : nullptr; s && s->normal && s->night && s->thermal && !s->secure && Get<bool>(door, "Usable")) {
        g_seen[door].secure = true;
        if (const Ref linked = Get<Ref>(door, "LinkedDoor")) g_seen[linked].secure = true;
        StepUp(kSafeAndSecure);
    }
}};

Hook g_turret{"ETurretController.KeyEvent", [](script::Frame& f) {
    const Ref turret = Get<Ref>(f.self, "LinkedTurret");
    const bool before = State(turret, "s_Deactivated");
    f.Original();
    if (before || g_seen[f.self].counted || !State(turret, "s_Deactivated")) return;
    g_seen[f.self].counted = true;
    StepUp(kExponentialHeat);
    StepUp(kInhumanMenace);
}};
Hook g_mine{"EWallMineInteraction.Interact", [](script::Frame& f) {
    const Ref mine = Get<Ref>(f.self, "WallMine");
    const bool sam = IsPlayer(f.Get<Ref>("Instigator"));
    f.Original();
    if (sam && mine && Get<bool>(f.self, "DefuseSuccessful")) StepUp(kCollector);
}};
Hook g_picked{"EPickLockSystem.s_Picked.BeginState", [](script::Frame& f) {
    f.Original();
    StepUp(kFieldAgent);
}};

// the technician of Kalinatek lives: his pattern gives him something to go on with at its end
Hook g_technician{"EPattern.Goal_Default", [](script::Frame& f) {
    f.Original();
    if (script::Find("P_2_2_2_Ktech_TechBonusRevived") == script::ClassOf(f.self)) Unlock(kUnsungHero);
}};

// ---- Deaths, and what the statistics know

script::Tick g_tick{[](const script::Moment&) {
    static int medkits = 0, talks = 0;
    const stats::Record& r = stats::Now();
    // a level or a save may have brought other numbers: only what comes one by one is new
    if (r.count[stats::kMedkits] == medkits + 1) StepUp(kInHouseMedic);
    if (r.count[stats::kInterrogated] == talks + 1) StepUp(kFriendlyChats);
    medkits = r.count[stats::kMedkits], talks = r.count[stats::kInterrogated];
}};

Hook g_dies{"EPlayerController.s_Dead.BeginState", [](script::Frame& f) {
    f.Original();
    g_execution = 0;
    if (stats::Mission(script::MapName()) < 0) return;
    profile_file::Set("deaths", profile_file::Number("deaths") + 1);
    if (Training()) profile_file::Set("training_failed", 1);
    profile_file::Save();
}};
Hook g_fails{"EPlayerController.EndMission", [](script::Frame& f) {
    f.Original();
    const bool complete = f.Get<bool>("bMissionComplete");  // now: mission_end.cpp has its say on it
    if (complete || !Training()) return;
    profile_file::Set("training_failed", 1);
    profile_file::Save();
}};
script::OnLevel g_level{[](bool from_save) {
    g_execution = 0;
    if (from_save || stats::Part(script::MapName()) != 0 || !Training()) return;
    profile_file::Set("training_failed", "");
    profile_file::Save();
}};

// the missions of this run that had something, as bits
int Mark(const char* key, int mission, bool with) {
    int bits = profile_file::Number(key);
    if (with) profile_file::Set(key, bits |= 1 << mission);
    return bits;
}
bool AllRated(const char* rating) {
    for (int i = 0; i < stats::kMissions; ++i)
        if (profile_file::Number(Key(rating, i), -1) < 100) return false;
    return true;
}

stats::WhenComplete g_complete{[](stats::Record& r, int mission) {
    if (!g_on.On()) return;
    for (int i = 0; i < stats::kAchievements; ++i)
        if (r.pending[i] && !Unlocked(i)) {
            profile_file::Set(Key("got.", i), std::min(Progress(i) + r.pending[i], 255));
            r.pending[i] = 0;
        }
    const auto& c = r.count;
    const bool training = mission == 0, elite = profile_mode::Elite();
    Unlock(training ? int(kActiveDuty) : kEnforcement + mission - 1);
    if ((Mark("missions", mission, true) & kAllMissions) == kAllMissions) {
        Unlock(kEchelonRecruit);
        if (Get<int>(script::Player(), "playerInfo.Difficulty") > 0) Unlock(kEchelonMercenary);
        if (elite) Unlock(kVeteran);
        if (elite && profile_mode::Permadeath()) Unlock(kEchelonElite);
        const int deaths = profile_file::Number("deaths");
        if (!deaths) Unlock(kSamaritan);
        if (deaths <= 3) Unlock(kGhostsDontDie);
        if (deaths <= 5) Unlock(kUrbanLegend);
    }
    if (AllRated("stealth.")) Unlock(kGreaterGood);
    if (AllRated("ghost.")) Unlock(kSplinterCell);

    constexpr int kWhole = kAllMissions | 1;
    if (Mark("no_rifle", mission, !r.main_gun) == kWhole) Unlock(kFiveSeveN);
    if (Mark("no_alarm", mission, !c[stats::kAlarm]) == kWhole) Unlock(kStealthOperative);
    if (Mark("few_killed", mission, c[stats::kEnemyKilled] + c[stats::kCivilianKilled] <= 3) == kWhole) Unlock(kPassiveAggression);
    if (Mark("no_medkit", mission, !c[stats::kMedkits]) == kWhole) Unlock(kImmune);

    if (c[stats::kAlarm] == (elite ? 2 : 3)) Unlock(kLiveOnTheEdge);
    if (!training && !c[stats::kIdentified]) Unlock(kArtOfUnseen);
    if (!training && !c[stats::kBodyFound] && c[stats::kEnemyKO] + c[stats::kEnemyKORequired] + c[stats::kEnemyKilled] + c[stats::kEnemyKilledRequired] > 0)
        Unlock(kSleepOvers);
    if (training && !profile_file::Number("training_failed")) Unlock(kPassingThrough);
    if (mission == 1 && !c[stats::kBullets]) Unlock(kPeaceStalker);
    const Ref sam = script::PlayerPawn();
    if (mission == 3 && !c[stats::kMedkits] && Get<int>(sam, "Health") == Get<int>(sam, "InitialHealth")) Unlock(kNonExistentTarget);
    if (mission == 5 && !r.main_gun && !r.main_gun_other) Unlock(kQuickDraw);
}};

// ---- The notice

constexpr float kSlides = 0.35f, kStays = 5.5f;

int g_in_title = 0;  // frames for which the page of the statistics says it

// in play it stands below the messages and the interactions, which have the top of the screen; on a menu's page it slides in from above
void Notice(Ref menu, uint32_t canvas, bool playing = false) {
    if (g_queue.empty() || !canvas || !menu) return;
    using Clock = std::chrono::steady_clock;
    static Clock::time_point last;
    const Clock::time_point now = Clock::now();
    const float passed = std::chrono::duration<float>(now - last).count();
    last = now;
    if (passed < 0.2f) g_shown += passed;
    if (g_shown >= kStays + 2 * kSlides) {
        g_queue.pop_front();
        g_shown = 0;
        return;
    }
    if (g_in_title) {
        --g_in_title;
        return;
    }
    const float in = std::clamp(std::min(g_shown, kStays + 2 * kSlides - g_shown) / kSlides, 0.0f, 1.0f);
    const Achievement& a = kList[g_queue.front()];
    X86Context& ctx = script::Context();
    const uint32_t font = R32(canvas + kFont), colour = R32(canvas + kColor), style = R32(canvas + 0x70);
    if (const Ref small = Get<Ref>(canvas, "ETextFont")) W32(canvas + kFont, small);
    const std::string title = language::Text("Achievement: ") + a.name;
    const int height = TextHeight(ctx, canvas);
    const int w = std::max(TextWidth(ctx, canvas, GuestText(title)), TextWidth(ctx, canvas, GuestText(a.text))) + 28, h = 2 * height + 18;
    const int x = 320 - w / 2, y = playing ? 150 : int(-float(h) + (float(h) + 28) * in);
    achievements::Box(ctx, menu, canvas, x, y, w, h);
    auto line = [&](int at, const std::string& s, uint32_t r, uint32_t g, uint32_t b) {
        const int width = TextWidth(ctx, canvas, GuestText(s));
        Virtual(ctx, canvas, kSetColor, {r / 2, g / 2, b / 2, 0xFF});  // drawn twice as bright
        Draw(ctx, canvas, 320 - width / 2, at, GuestText(s));
    };
    if (y > 0) {
        line(y + 8, title, 150, 158, 124);
        line(y + 10 + height, a.text, 180, 180, 180);
    }
    W32(canvas + kFont, font);
    W32(canvas + kColor, colour);
    W32(canvas + 0x70, style);
}
Ref Menu() { return script::Player() ? Get<Ref>(script::Player(), "myHUD.GameMenuHUD") : 0; }

Hook g_draw{"EchelonMainHUD.MainHUD.PostRender", [](script::Frame& f) {
    f.Original();
    Notice(Menu(), f.Get<Ref>("C"), true);
}};
Hook g_draw_paused{"EchelonMainHUD.s_GameMenu.PostRender", [](script::Frame& f) {
    f.Original();
    Notice(Menu(), f.Get<Ref>("C"));
}};
Hook g_draw_end{"EGameMenuHUD.s_MissionComplete.PostRender", [](script::Frame& f) {
    f.Original();
    Notice(f.self, f.Get<Ref>("Canvas"));
}};

const std::vector<int>& Ids() {
    static const std::vector<int> ids = [] {
        std::vector<int> v;
        for (int i = 0; i < stats::kAchievements; ++i)
            if (kList[i].name) v.push_back(i);
        return v;
    }();
    return ids;
}
constexpr int kPerPage = 12;

}  // namespace

namespace achievements {

bool On() { return g_on.On(); }
std::string Title(const std::string& usual) {
    if (g_queue.empty()) return usual;
    g_in_title = 2;
    return language::Text("Achievement: ") + kList[g_queue.front()].name;
}
int Pages() { return (int(Ids().size()) + kPerPage - 1) / kPerPage; }

void DrawPage(X86Context& ctx, uint32_t canvas, int x, int y, int w, int page) {
    const std::vector<int>& ids = Ids();
    const int pitch = std::min(TextHeight(ctx, canvas) + 1, 15);
    auto put = [&](int at, const std::string& s, uint32_t grey) {
        Virtual(ctx, canvas, kSetColor, {grey / 2, grey / 2, grey / 2, 0xFF});  // drawn twice as bright
        Draw(ctx, canvas, at, y, GuestText(s));
    };
    for (int i = page * kPerPage; i < std::min(int(ids.size()), (page + 1) * kPerPage); ++i, y += 2 * pitch + 3) {
        const int id = ids[size_t(i)];
        const Achievement& a = kList[id];
        const bool won = Unlocked(id);
        const std::string state = won ? "Unlocked" : a.goal > 1 ? std::to_string(std::min(Count(id), a.goal)) + "/" + std::to_string(a.goal) : "";
        if (won) Virtual(ctx, canvas, kSetColor, {75, 79, 62, 0xFF});
        else Virtual(ctx, canvas, kSetColor, {90, 90, 90, 0xFF});
        Draw(ctx, canvas, x, y, GuestText(a.name));
        if (!state.empty()) Draw(ctx, canvas, x + w - TextWidth(ctx, canvas, GuestText(state)), y, GuestText(state));
        y += pitch;
        put(x + 10, a.text, won ? 130 : 110);
        y -= pitch;
    }
}

}  // namespace achievements
