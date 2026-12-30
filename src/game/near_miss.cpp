// A guard notices a shot of Sam's that just misses his head, where the game only knew of the ones that hit him or something near.
// After EWeapon.uc CheckBulletNearMiss of Enhanced SC (MIT, (c) 2026 Joshhhuaaa). There it goes through walls as well: here the
// shot ends where it hit
#include <cmath>

#include "common/enhanced.h"
#include "script.h"
#include "unreal.h"

using namespace script;

namespace {

enhanced::Option g_option{"GAMEPLAY", "near_misses", "GUARDS NOTICE NEAR MISSES", true};

constexpr float kNear = 50;  // cm from the head

Vector Minus(Vector a, Vector b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float Dot(Vector a, Vector b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

void Shot(Frame& f) {
    f.Original();
    if (!g_option.On()) return;
    const Ref shooter = Get<Ref>(f.self, "Controller");
    if (!shooter || shooter != Player()) return;
    const Ref hit = f.Get<Ref>("HitActor"), sam = PlayerPawn();
    const Vector start = f.Get<Vector>("StartTrace"), end = f.Get<Vector>(hit ? "HitLocation" : "EndTrace");
    const Vector way = Minus(end, start);
    const float length = std::sqrt(Dot(way, way));
    if (length < 1) return;
    for (const Ref pawn : Actors("EPawn")) {
        if (pawn == sam || pawn == hit || Get<int>(pawn, "Health") <= 0) continue;
        const Ref ai = Get<Ref>(pawn, "Controller");
        if (!ai || !unreal::IsA(ai, "EAIController") || !Get<Ref>(ai, "Group") || !Get<Ref>(ai, "AIEvent")) continue;
        const std::string state = unreal::StateOf(ai);  // one who hears and sees nothing now
        if (unreal::Same(state, "s_Unconscious") || unreal::Same(state, "s_Carried") || unreal::Same(state, "s_Dead")) continue;
        Vector head = Get<Vector>(pawn, "Location");
        head.z += 0.85f * Get<float>(pawn, "CollisionHeight");
        const Vector to = Minus(head, start);
        const float along = Dot(to, way) / length, off2 = Dot(to, to) - along * along;
        if (along <= 0 || along >= length || off2 >= kNear * kNear) continue;
        Call(ai, "NotifyShotJustMissed", {sam});
    }
}

Hook g_shot{"EWeapon.TraceFire", Shot}, g_shotgun{"EFranchiSPAS12.TraceFire", Shot};

}  // namespace
