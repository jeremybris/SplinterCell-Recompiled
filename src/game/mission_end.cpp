// The end of a mission stays as it was decided, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa): EPlayerController.uc EndMission,
// EchelonLevelInfo.uc GameOver, EWeapon.uc Fire, EDog.uc, EPawn.uc TakeDamage, EPattern.uc LevelChange
#include "script.h"
#include "unreal.h"

using namespace script;

namespace {

Store<int> g_won{"mission_won"};  // [0]: until the level goes. No save can be made then

bool Won() {
    const int* const won = g_won.Find(0);
    return won && *won;
}

Hook g_end{"EPlayerController.EndMission", [](Frame& f) {
               // a Sam who is dead has not won
               if (f.Get<bool>("bMissionComplete") && Get<int>(f.self, "EPawn.Health") <= 0) f.Set("bMissionComplete", false);
               const int before = Get<int>(f.self, "iGameOverMsg", -1);
               const bool won = f.Get<bool>("bMissionComplete") && (before == -1 || before == f.Get<int>("iFailureType"));
               f.Original();
               if (!won) return;
               Set(f.self, "bInvincible", true);  // nor can he die now
               g_won[0] = 1;
           }};

// and nobody shoots or shouts under the last words
Hook g_fire{"EWeapon.Fire", [](Frame& f) {
                const Ref by = Get<Ref>(f.self, "Controller");
                if (!Won() || !by || by == Player()) f.Original();
            }};
void Silent(Frame& f) {
    if (!Won()) f.Original();
}
Hook g_barks{"EchelonLevelInfo.Timer", Silent}, g_dog_bark{"EDog.PlayDogBark", Silent}, g_dog_attack{"EDog.PlayDogAttack", Silent};

void Hurt(Frame& f) {
    if (Won() && (unreal::IsA(f.self, "EWilkes") || unreal::IsA(f.self, "EFrances"))) return;
    f.Original();
}
Hook g_hurt{"EPawn.TakeDamage", Hurt}, g_hurt_sitting{"EPawn.s_Sitting.TakeDamage", Hurt},
    g_hurt_grabbed{"EPawn.s_Grabbed.TakeDamage", Hurt}, g_hurt_carried{"EPawn.s_Carried.TakeDamage", Hurt},
    g_hurt_moving{"EPawn.s_Transition.TakeDamage", Hurt};

// After the last alarm the mission is lost while Lambert still speaks: running into the next level saved it. Where no scene
// ends the mission at that alarm, the way stays open
Hook g_travel{"EPattern.LevelChange", [](Frame& f) {
                  const Ref level = Level();
                  if (!Get<bool>(level, "bIgnoreAlarmStage") && Get<int>(level, "AlarmStage") >= 4 && Get<Ref>(level, "AlarmPattern")) return;
                  f.Original();
              }};

}  // namespace
