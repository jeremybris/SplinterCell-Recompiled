// Guards and their surroundings, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa)
#include "level_fix.h"
#include "unreal.h"

using namespace script;

namespace {

void Tell(Ref ai, int type, Ref other) {  // his group, that it happened to him
    const Ref event = Get<Ref>(ai, "AIEvent"), group = Get<Ref>(ai, "Group");
    if (!event || !group) return;
    Call(event, "Reset");
    Set(event, "EventType", type);
    Set(event, "EventTarget", other);
    Set(event, "EventLocation", Get<Vector>(other, "Location"));
    Call(group, "AIEventCallBack", {ai, event});
}

// EAIController.uc, damageAttitudeTo of s_KeyPadInteract and s_ElevatorInteract: a guard hit while he uses a keypad or a lift
// button stayed there for good, as nothing told him to go on
Hook g_attitude{"EAIController.damageAttitudeTo", [](Frame& f) {
                    const bool keypad = f.In("s_KeyPadInteract");
                    if (!keypad && !f.In("s_ElevatorInteract")) return f.Original();
                    const Ref other = f.Get<Ref>("Other");
                    const bool player = other && other == PlayerPawn();
                    const std::string type = unreal::NameOf(f.Get<Ref>("DamageType"));
                    if (unreal::Same(type, "EKnocked") && player) {
                        if (f.Get<int>("PillTag") == 1) return f.Original();  // on the head: he is out
                        if (keypad) {
                            if (const Ref pad = Get<Ref>(f.self, "Interaction")) Call(pad, "LockOwner", {false});
                            Set(f.self, "Interaction", Ref(0));
                            Set(f.self, "bInteractionActive", false);
                        }
                        Set(f.self, "bInteractionComplete", false);
                        Set(f.self, "m_LastStateName", Name("s_Alert"));
                        GotoState(f.self, "s_Alert");
                        return Tell(f.self, 11, other);
                    }
                    if (!other || f.Get<float>("Damage") <= 0) return f.Original();
                    if (player) Call(f.self, "UpdatePlayerLocation", {other, true, true});
                    const Name last = Get<Name>(f.self, "m_LastStateName");
                    Tell(f.self, 11, other);
                    if (f.In(keypad ? "s_KeyPadInteract" : "s_ElevatorInteract") && last.id)
                        GotoState(f.self, last.Text().c_str());
                }};

// EVolume.uc Touch: what kills Sam where he falls to his death left guards standing there alive
Hook g_fall{"EVolume.Touch", [](Frame& f) {
                f.Original();
                if (!Get<bool>(f.self, "bDyingZone")) return;
                const Ref pawn = f.Get<Ref>("Other");
                if (!pawn || pawn == PlayerPawn() || !unreal::IsA(pawn, "EPawn") || Get<int>(pawn, "Health") <= 0) return;
                const Ref ai = Get<Ref>(pawn, "Controller");
                if (!ai || !unreal::IsA(ai, "EAIController")) return;
                const Ref by = level_fix::Down(pawn) ? PlayerPawn() : 0;  // thrown there, or his own bad step
                Call(pawn, "TakeDamage", {1000, by, Get<Vector>(pawn, "Location"), Vector{}, Vector{}, Find("EAmbientPain"), 0});
            }};

// EPattern.uc CheckPlayerPlan: more of what Sam can be busy with while the president's guards wait for him
Hook g_plan{"EPattern.CheckPlayerPlan", [](Frame& f) {
                const Name label = f.Get<Name>("JumpLabel");
                f.Original();
                const std::string state = unreal::StateOf(Player());
                for (const char* busy : {"s_CameraJammerTargeting", "s_LaserMicTargeting", "s_ShortRangeAttack", "s_UsingPalm"})
                    if (unreal::Same(state, busy)) return void(Call(f.self, "GotoPatternLabel", {label}));
            }};

}  // namespace
