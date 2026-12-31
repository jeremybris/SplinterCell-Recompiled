// What goes wrong in single levels, after the patterns of Enhanced SC (MIT, (c) 2026 Joshhhuaaa; UnrealScript/EchelonPattern).
// Each part names its level and the mod's file. Level numbers as in the files' names. Places in the code are SC_SCRIPT_DUMP's
#include "core/log.h"
#include "level_fix.h"
#include "unreal.h"

using namespace script;
using namespace level_fix;

namespace {

int EventOf(const Frame& f) { return Get<bool>(f.self, "bDisableMessages") ? 0 : Get<int>(f.Get<Ref>("Event"), "EventType"); }

bool Is(Ref object, const char* class_name) { return unreal::Same(PathOf(ClassOf(object)), class_name); }

enum { kDead = 17, kGrabbed = 20 };  // what a group hears

// ---- Training, P_0_0_3_TrainingT3_Hidebody06.uc: the guard who looks for the body may not be grabbed either

Hook g_hide_body{"P_0_0_3_TrainingT3_Hidebody06.EventCallBack", [](Frame& f) {
                     f.Original();
                     const Ref seized = Get<Ref>(Player(), "m_AttackTarget");
                     if (EventOf(f) == kGrabbed && seized && seized == PawnOf(f.self, 1)) Jump(f.self, "OffDamage2");
                 }};

// ---- Defense Ministry, P_1_2_2DefMin_ParkingRush.uc: Wilkes waited while Sam held the last guard

Hook g_parking{"P_1_2_2DefMin_ParkingRush.EventCallBack", [](Frame& f) {
                   f.Original();
                   if (EventOf(f) == kGrabbed) Jump(f.self, "DeadFlag");
               }};

// P_1_2_2DefMin_NikoFilesDownload.uc: with the files on their way the alarms count no more, the goal is done and the next one is
// there: not only after the first lines, or never for one who does not wait for them
Hook g_files{"EPattern.GotoPatternLabel", [](Frame& f) {
                 const bool now = f.Get<Name>("Label") == Name("SecondHack") && Is(f.self, "P_1_2_2DefMin_NikoFilesDownload");
                 f.Original();
                 if (!now) return;
                 constexpr const char *kKeys = "P_1_2_2DefMin_NikoFilesDownload", *kFile = "Localization\\P_1_2_2DefenseMinistry";
                 Call(f.self, "IgnoreAlarmStage", {true});
                 Call(f.self, "GoalCompleted", {Name("1_2_8")});
                 if (!Goal("1_2_7")) Call(f.self, "AddGoal", {Name("1_2_7"), "", 1, "", kKeys, "Goal_0022L", kFile, kKeys, "Goal_0023L", kFile});
             }};

// a goal the player has: the list takes one twice
Hook g_goal{"EPattern.AddGoal", [](Frame& f) {
                const std::string id = f.Get<Name>("ID").Text();
                if (unreal::Same(id, "1_2_7") && Is(f.self, "P_1_2_2DefMin_NikoFilesDownload") && Goal("1_2_7")) return;
                f.Original();
            }};

// ---- CIA

// P_2_1_0_CIA_Comms.uc, P_2_1_0_CIA_Fan.uc: past the fan while Lambert still spoke, his speech broke off, the goals did not come
// and the box for speech stayed taken
Wait g_fan{"P_2_1_0_CIA_Comms", "FanSuccess", 0x2D3}, g_fan_miss{"P_2_1_0_CIA_Comms", "FanMiss", 0x279};
OnJump g_fan_passed{"P_2_1_0_CIA_Comms", "FanSuccess", [](Ref p) {
                        Set(p, "FanSuccess", 1);
                        return false;
                    }};

// both ways past the fan had a checkpoint, and Sam meets the other one again on his way
Hook g_one_save{"EVolume.Touch", [](Frame& f) {
                    const bool saves = Get<bool>(f.self, "bSavegame");
                    f.Original();
                    if (!saves || Get<bool>(f.self, "bSavegame") || !OnMap("2_1_0CIA")) return;
                    const std::string tag = Get<Name>(f.self, "Tag").Text();
                    const char* const other = unreal::Same(tag, "FromFirst") ? "FromSecond" : unreal::Same(tag, "FromSecond") ? "FromFirst" : nullptr;
                    if (!other) return;
                    for (const Ref v : Actors("EVolume"))
                        if (Get<Name>(v, "Tag") == Name(other)) Set(v, "bSavegame", false);
                }};

// P_2_1_2_CIA_Levelpattern.uc: Dougherty's death is a failure as well. The scene left at once if it was he who died
Hook g_dougherty{"EPattern.CheckIfIsDead", [](Frame& f) {
                     if (f.Get<int>("CharIndex") == 2 && Is(f.self, "P_2_1_2_CIA_Levelpattern")) return;
                     f.Original();
                 }};

// ---- Kalinatek

// P_2_2_1_Ktech_InterceptedComms.uc: two dead men had a talk
OnJump g_intercepted{"P_2_2_1_Ktech_InterceptedComms", "IComm2217", [](Ref) {  // by name: before its first jump the scene knows nobody
                         return Down(Named("EPawn", "EMafiaMuscle13")) || Down(Named("EPawn", "EMafiaMuscle11"));
                     }};

// P_2_2_2_Ktech_HostagesWallMines.uc: the checkpoint after the wall mines came 5 s later, with Sam standing still
Patch g_wall_mines{"P_2_2_2_Ktech_HostagesWallMines.Pattern", "61 00 1E f:5 16", "61 00 1E f:1.5 16"};

// Ivan and the guard beside him could not be carried. A map's change in the mod
void Bodies() {
    if (!OnMap("2_2_2_Kalinatek")) return;
    for (const auto& [cls, name] : {std::pair{"EIvan", "EIvan0"}, {"EMafiaMuscle", "EMafiaMuscle17"}})
        if (const Ref a = Named(cls, name)) Set(a, "bNoPickupInteraction", false);
}

// P_2_2_3_Ktech_OutroCinematic.uc: Wilkes can come to no harm before his own scene
bool Safe(Ref pawn) {
    if (!unreal::Same(unreal::NameOf(pawn), "EWilkes1") || !OnMap("2_2_3_Kalinatek")) return false;
    for (const Ref p : Actors("P_2_2_3_Ktech_OutroCinematic"))
        if (Get<bool>(p, "bIsRunning")) return false;
    return true;
}
Hook g_wilkes{"EPawn.TakeDamage", [](Frame& f) {
                  if (!Safe(f.self)) f.Original();
              }};

// ---- Chinese Embassy

// P_4_1_1_CEmb_ZetsGoToNextLevel.uc: to the next level only after the talk with the contact, if he can still talk
OnJump g_next_level{"P_4_1_1_CEmb_ZetsGoToNextLevel", "Milestone", [](Ref) {
                        if (GoalDone("4_1_1") || Down(Named("EPawn", "ECIABureaucrat0"))) return false;
                        for (const Ref v : Actors("EVolume"))  // it speaks once only, and has to again
                            if (Get<Name>(v, "GroupTag") == Name("NextLevel")) Set(v, "bAlreadyVisited", false);
                        return true;
                    }};

// P_4_1_1_CEmb_TempIntro.uc: Frances hurt and then dead began Lambert's last words twice
OnJump g_failed_once{"P_4_1_1_CEmb_GameOver", "MissionFailed", [](Ref p) { return CodeAt(p) >= 0 && Get<bool>(p, "bIsRunning"); }};

// P_4_1_2_CEmb_FeirongGuards.uc, P_4_1_2_CEmb_WTF.uc: Feirong's guards killed at once, before the last talk was heard, and
// Lambert spoke of the wrong thing. Every other death stays the level's own business
OnJump g_wrong_words{"P_4_1_2_CEmb_WTF", "WTF", [](Ref) {
                         if (Get<int>(Level(), "VarObject.LastMikDone")) return false;
                         if (!Dead(Named("EPawn", "EChineseSoldier25")) && !Dead(Named("EPawn", "EChineseSoldier26"))) return false;
                         for (const Ref p : Actors("P_4_1_2_CEmb_FeirongGuards")) {
                             if (!Get<bool>(p, "bDisableMessages")) Jump(p, "FeirongGuards");
                             return true;
                         }
                         return false;
                     }};

// P_4_3_0_Communications.uc: the keypad's explanation cut Lambert's first speech off
Wait g_keypad{"P_4_3_0_Communications", "ThermalKeypadExplanationA", 0x332};

// P_4_3_1_BasementData.uc: with the data in Sam's hands the men still shot the computer, and that was a failure
Store<int> g_data{"basement_data", kSaved};
OnJump g_data_got{"P_4_3_1_BasementData", "DataRetreived", [](Ref p) {
                      g_data[p] = 1;
                      return false;
                  }};
OnJump g_data_lost{"P_4_3_1_BasementData", "FeirongComputerDestroyed", [](Ref p) {
                       const int* const got = g_data.Find(p);
                       return got && *got;
                   }};

// P_4_3_2_InterceptedComms.uc: the same words at each step through the fire
Store<int> g_fire{"document_fire", kSaved};
OnJump g_document_fire{"P_4_3_2_InterceptedComms", "DocumentFire", [](Ref p) { return g_fire[p]++ > 0; }};

// ---- Caspian Oil Refinery, P_1_3_3OilRig_PostHubOthers.uc: shots at a window that is broken

Store<int> g_window{"window_shot", kSaved};
OnJump g_window_shot{"P_1_3_3OilRig_PostHubOthers", "SassyWindo", [](Ref p) {
                         const int* const shot = g_window.Find(p);
                         return shot && *shot;
                     }};
Hook g_window_breaks{"EPattern.SendUnrealEvent", [](Frame& f) {
                         f.Original();
                         if (f.Get<Name>("EventName") == Name("SassyWindo") && Is(f.self, "P_1_3_3OilRig_PostHubOthers")) g_window[f.self] = 1;
                     }};

// ---- Abattoir

// P_4_2_1_Abt_Court2Backup.uc: alarms do not count for half a second there. Called again in it, they never counted any more
OnJump g_court{"P_4_2_1_Abt_Court2Backup", nullptr, [](Ref p) {
                   const int at = CodeAt(p);
                   if ((at >= 0xAB && at <= 0xBF) || (at >= 0xEE && at <= 0x102))
                       Call(p, "SendPatternEvent", {Name("ALStage"), Name("AlarmStageON")});
                   return false;
               }};

// P_4_2_1_Abt_Lvl1Room1.uc: a man who only goes to look has not found Sam. While the scene alone leads the men it has to
// let them go, or nobody goes to look
Hook g_room{"P_4_2_1_Abt_Lvl1Room1.EventCallBack", [](Frame& f) {
                if (EventOf(f) != 7 || Get<bool>(f.self, "bEventExclusivity")) f.Original();
            }};

// P_4_2_2_Abt_LambertNote.uc: no failure over alarms in the fight that cannot be avoided, and Grinko's goal once
Hook g_long_dan{"EPattern.EndConversation", [](Frame& f) {
                    f.Original();
                    if (Is(f.self, "P_4_2_2_Abt_LambertNote")) Call(f.self, "IgnoreAlarmStage", {true});
                }};
OnJump g_grinko{"P_4_2_2_Abt_LambertNote", "KillGrinko", [](Ref) { return Goal("KillGrinko") != 0; }};

// ---- Presidential Palace, P_5_2_NikoCrisCurtain.uc: Cristavi may not die, after Nikoladze neither

Hook g_cristavi{"EPattern.SendPatternEvent", [](Frame& f) {
                    f.Original();
                    if (f.Get<Name>("JumpLabel") == Name("NoExtra") && Is(f.self, "P_5_2_NikoCrisCurtain") && Dead(PawnOf(f.self, 3)))
                        Call(f.self, "GotoPatternLabel", {Name("CrisDied")});
                }};

OnLevel g_level{[](bool) { Bodies(); }};

}  // namespace
