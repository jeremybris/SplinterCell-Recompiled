// Elite difficulty, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa): EchelonGameInfo.uc Login, EchelonLevelInfo.uc IncreaseAlarmStage,
// EVolume.uc, EWallMine.uc, ETimer.uc, P_1_2_1DefMin_IntroCall.uc, P_1_2_2DefMin_ElevPattern.uc, P_2_1_0_CIA_Comms.uc,
// P_2_1_1_CIA_Comms.uc and P_4_3_0/1/2_Communications.uc. Only for a profile made with it, see profile_mode.cpp.
//
//   Hard, with 100 health as there (Hard is 198 on this console, 132 on the PC)
//   No ammunition at a mission's start, but for the one or two shots that two of them cannot do without. The training keeps it
//   The third alarm is the last. CIA HQ takes none until its server has been reached
//   No checkpoints but the one at the start of each level, kept as LATEST: the mod has its automatic save there
//   Two countdowns are shorter, wall mines go off after half a second
#include "common/language.h"
#include "common/enhanced.h"
#include "core/host_file.h"
#include "core/log.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
#include "mission_stats.h"
#include "profile_mode.h"
#include "script.h"

using namespace kernel;
using script::Frame;
using script::Get;
using script::Ref;
using script::Set;

namespace {

constexpr int kHealth = 100;

bool g_keep = false;     // a level began, and its start is not saved yet
float g_seconds = 0;     // since then

bool Map(const char* name) { return !_stricmp(script::MapName().c_str(), name); }
bool Training() { return stats::Mission(script::MapName()) == 0; }

bool OneAlarm() {
    if (Map("2_1_0CIA")) return true;
    return Map("2_1_1CIA") && !Get<bool>(script::Level(), "VarObject.ServerDone");
}

// the shots a mission needs, for a camera or two lights
int Needed() {
    const int mission = stats::Mission(script::MapName());
    return mission == 2 ? 1 : mission == 8 ? 2 : 0;
}

void Disarm(Ref player) {
    if (Training()) return;
    const Ref pistol = Get<Ref>(player, "HandGun"), rifle = Get<Ref>(player, "MainGun");
    if (!stats::WentOn())
        for (const Ref gun : {pistol, rifle})
            if (gun) {
                Set(gun, "Ammo", 0);
                Set(gun, "ClipAmmo", 0);
            }
    const int shots = Needed() - stats::Now().count[stats::kBullets];
    if (pistol && shots > 0 && Get<int>(pistol, "Ammo") == 0 && Get<int>(pistol, "ClipAmmo") == 0) {
        Set(pistol, "Ammo", shots);
        Set(pistol, "ClipAmmo", shots);
    }
}

script::Hook g_alarm{"EchelonLevelInfo.IncreaseAlarmStage", [](Frame& f) {
    if (!profile_mode::Elite()) return f.Original();
    const int stage = Get<int>(f.self, "AlarmStage");
    if (Get<bool>(f.self, "bIgnoreAlarmStage") || stage >= 3) return f.Original();
    // the original warns at 3 and ends the mission at 4
    const bool last = stage == 2 || OneAlarm();
    if (last || stage == 1) Set(f.self, "AlarmStage", last ? 3 : 2);
    f.Original();
    if (!last && stage == 1) Set(f.self, "AlarmStage", 2);
}};

script::Hook g_checkpoint{"EVolume.Touch", [](Frame& f) {
    if (Get<bool>(f.self, "bSavegame") && Get<bool>(f.Get<Ref>("Other"), "bIsPlayerPawn") && profile_mode::Elite()) Set(f.self, "bSavegame", false);
    f.Original();
}};

// the question at a level's start: its save is made below
script::Hook g_question{"EPlayerController.InitialSave", [](Frame& f) {
    if (Training() || !profile_mode::Elite()) f.Original();
}};

void ShortFuse(Ref mine) {
    if (Get<float>(mine, "ExplosionDelay") > 0.5f) Set(mine, "ExplosionDelay", 0.5f);
}
script::Hook g_mine{"EWallMine.PostBeginPlay", [](Frame& f) {
    f.Original();
    if (profile_mode::Elite()) ShortFuse(f.self);
}};

script::OnLevel g_level{[](bool from_save) {
    g_keep = false;
    g_seconds = 0;
    if (!profile_mode::Elite()) return;
    if (from_save) return;
    for (const Ref mine : script::Actors("EWallMine")) ShortFuse(mine);
    const float from = Map("2_1_0CIA") ? 100.f : Map("2_2_2_Kalinatek") ? 150.f : 0, to = from == 100.f ? 60.f : 120.f;
    if (from)
        for (const Ref timer : script::Actors("ETimer"))
            if (Get<float>(timer, "TimerDelay") == from) Set(timer, "TimerDelay", to);
    g_keep = stats::Mission(script::MapName()) > 0;  // the training does it itself
}};

script::Tick g_tick{[](const script::Moment& m) {
    if (!g_keep || m.paused) return;
    g_seconds += m.seconds;
    const Ref player = script::Player();
    if (g_seconds < 1.5f || !player || Get<bool>(player, "bStopInput") || Get<bool>(player, "bInCinematic") || Get<int>(script::PlayerPawn(), "Health") <= 0) return;
    g_keep = false;
    script::Call(player, "ConsoleCommand", {"SAVEGAME FILENAME=TEMP"});  // checkpoint.cpp keeps it beside the slots
    if (OneAlarm()) script::Call(player, "SendTransmissionMessage", {language::Text("One alarm ends the mission until you reach the server."), 1});
}};

}  // namespace

// 0x1472D0 (this = the player's controller; no arguments) makes a level Hard once it is there, but not for a save: Sam has two
// thirds of his health, all others half as much again
X86_EXTERN_FUNC(__imp__sub_001472D0);
X86_FUNC(sub_001472D0) {
    const Ref player = ctx.ecx;
    const bool elite = profile_mode::Elite();
    constexpr uint32_t kInfo = 0x764, kDifficulty = 0x298;
    if (elite && R32(player + kInfo)) W32(R32(player + kInfo) + kDifficulty, 1);
    __imp__sub_001472D0(ctx, base);
    if (!elite) return;
    const X86Context saved = ctx;
    if (const Ref sam = Get<Ref>(player, "EPawn")) {
        const int health = Get<int>(sam, "Health");
        Set(sam, "InitialHealth", kHealth);
        Set(sam, "Health", stats::WentOn() ? std::min(health, kHealth) : kHealth);
    }
    Disarm(player);
    LOGR("elite: %d health, %d shots", Get<int>(player, "EPawn.Health"), Get<int>(player, "HandGun.Ammo"));
    ctx = saved;
}
