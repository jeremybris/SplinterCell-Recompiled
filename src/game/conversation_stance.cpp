// Sam takes the stance of who he talks to, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EPlayerController.uc, s_Conversation): he
// crouches beside one who lies hurt or crouches, and stands up before one who stands, instead of talking to knees or over a
// head; and he looks down at one who sits. The console leaves him as he came.
#include <algorithm>
#include <cmath>

#include "gadgets.h"

namespace {

using namespace gadgets;

struct Talk {
    float left = 0;  // of the movement
    bool crouch = false;
};
Store<Talk> g_talk{"talk"};

bool Low(Ref pc) {  // the other one
    const Ref interaction = Get<Ref>(pc, "Interaction");
    const Ref npc = interaction && Has(interaction, "Npc") ? Get<Ref>(interaction, "Npc") : 0;
    return npc && (Get<bool>(npc, "bIsCrouched") || Get<bool>(npc, "bDyingDude") || unreal::IsA(Get<Ref>(interaction, "Owner"), "EBaxter"));
}
bool WithSomebody(Ref pc) {
    const Ref interaction = Get<Ref>(pc, "Interaction");
    return interaction && Has(interaction, "Npc") && Get<Ref>(interaction, "Npc");
}

void Settle(Ref pc, bool crouch) {
    const Ref pawn = Get<Ref>(pc, "EPawn");
    Call(pawn, "LoopAnimOnly", {Get<Name>(pawn, crouch ? "AWaitCrouch" : "AWait"), kSkip, 0.2f});
    Call(Get<Ref>(pc, "m_camera"), "SetMode", {crouch ? 1 : 0});
}

Hook g_begin{"EPlayerController.s_Conversation.BeginState", [](Frame& f) {
    f.Original();
    const Ref pawn = Get<Ref>(f.self, "EPawn");
    Talk& t = g_talk[f.self];
    t = {};
    if (!Alive(pawn) || !WithSomebody(f.self)) return;
    const bool low = Low(f.self);
    if (low == Get<bool>(pawn, "bIsCrouched")) return;
    const Name move = Get<Name>(pawn, "AWaitCrouchIn");
    Set(pawn, "bWantsToCrouch", low);
    if (!low) Call(pawn, "UnCrouch", {false});
    if (low) Call(pawn, "PlayAnimOnly", {move, kSkip, 0.2f});
    else Call(pawn, "PlayAnimOnly", {move, kSkip, kSkip, true});
    t.crouch = low;
    t.left = std::clamp(Call(pawn, "GetAnimtime", {move}).Get<float>(), 0.05f, 2.0f);
}};

Hook g_move{"EPlayerController.s_Conversation.PlayerMove", [](Frame& f) {
    f.Original();
    if (Talk& t = g_talk[f.self]; t.left > 0 && (t.left -= f.Get<float>("DeltaTime")) <= 0) Settle(f.self, t.crouch);
    const Ref npc = Get<Ref>(f.self, "Interaction.Owner"), pawn = Get<Ref>(f.self, "EPawn");
    if (!npc || !pawn || !InState(npc, "s_Sitting")) return;
    const Vector to = Get<Vector>(npc, "Location"), from = Get<Vector>(pawn, "Location");
    Rotator look = Direction({to.x - from.x, to.y - from.y, to.z - from.z});
    look.pitch = std::clamp(look.pitch, -16384, -4096);  // down
    Call(pawn, "LookAt", {0, Along(look), Along(Get<Rotator>(pawn, "Rotation")), -60.0f, 60.0f, -60.0f, 60.0f});
}};

}  // namespace
