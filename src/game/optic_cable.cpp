// The optic cable, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EOpticCable.uc; EPlayerController.uc, s_OpticCable):
// - option: it shows what the goggles are set to, so night and heat vision can be changed in it. The console always gives night
//   vision
// - Sam really crouches before the door and stands up again after it: only his picture did, while the camera and what others
//   bump into stayed at the height of one who stands
// - the view turns all the way to its ends: a turn that would have gone past an end was dropped, so with a quick stick or a mouse
//   it stopped before
// - the cable is first heard being put in, then at work
// - CROUCH leaves it, as FIRE does, and a cinematic that begins meanwhile does too
#include <algorithm>
#include <cstdlib>

#include "common/enhanced.h"
#include "gadgets.h"

namespace {

using namespace gadgets;

enhanced::Option g_visions{"GADGETS", "optic_cable_visions", "VISIONS IN OPTIC CABLE", true};

constexpr int kNight = 11, kRange = 13000;

struct Cable {
    float sound = 0;     // until it is heard at work
    int own = 0;         // the mode it has of its own, 0 while the goggles' counts
    bool stood = false;  // Sam, before he used it
};
Store<Cable> g_cable{"optic_cable", kSaved};

Ref CableOf(Ref pc) {
    const Ref item = Get<Ref>(pc, "EPawn.HandItem");
    return item && Has(item, "camera_rotation") ? item : 0;
}

void Mode(Ref cable, Ref pc) {
    Cable& c = g_cable[cable];
    const int own = g_visions.On() ? 0 : kNight;
    if (own == c.own) return;
    c.own = own;
    if (own) Call(pc, "SetCameraMode", {cable, own});
    else Call(pc, "PopCamera", {cable});  // then the player's own camera counts, which the goggles set
}

Hook g_view{"EOpticCable.HudView", [](Frame& f) {
    f.Original();
    const Ref pc = Get<Ref>(f.self, "Controller");
    if (!f.Get<bool>("bIn") || !pc) return;
    g_cable[f.self].own = kNight;  // as the game has just set it
    Mode(f.self, pc);
}};

Hook g_goggles{"EPlayerController.s_OpticCable.ProcessHeadSet", [](Frame& f) {
    const Ref cable = CableOf(f.self);
    if (g_visions.On() && cable && InState(cable, "s_Sneaking") && !Get<bool>(f.self, "bInTransition"))
        CallFunction(f.self, Find("EPlayerController.ProcessHeadSet"), {f.Get<float>("i")});
}};

// ---- Turning

int Signed(int angle) { return int16_t(angle & 0xFFFF); }

Hook g_turn{"EOpticCable.s_Sneaking.Tick", [](Frame& f) {
    const Ref pc = Get<Ref>(f.self, "Controller");
    if (!pc) return;
    Mode(f.self, pc);
    Cable& c = g_cable[f.self];
    if (c.sound > 0 && (c.sound -= f.Get<float>("DeltaTime")) <= 0) Play(f.self, "Play_CamEspionRun", 0);

    Rotator r = Get<Rotator>(f.self, "camera_rotation");
    const float turn = std::clamp(Get<float>(pc, "aTurn") * Get<float>(f.self, "Damping"), float(-kRange), float(kRange));
    const int start = Get<int>(f.self, "start_yaw"), from = Signed(r.yaw - start);
    const int by = std::clamp(from + int(turn), 1 - kRange, kRange - 1) - from;
    r.yaw = Signed(start + from + by);
    r.roll += by;
    Set(f.self, "camera_rotation", r);
    if (by) {  // it trembles as it is turned
        const auto noise = [by] { return int((float(std::rand()) / float(RAND_MAX) - 0.5f) * float(by) / 2); };
        r.roll += noise();
        r.yaw += noise();
    }
    Call(pc, "SetRotation", {r});
}};

// ---- Its sound

Native g_sound{"OpticCableSound", [](Frame& f) {
    const Ref in = FindObject("Sound", "Play_FisherEquipEspionCam");
    const float seconds = in ? Call(f.self, "GetSoundDuration", {in}).Get<float>() : 0;
    if (in) Call(f.self, "PlaySound", {in, 3});
    g_cable[f.self].sound = std::clamp(seconds, 0.01f, 3.0f);
}};
Patch g_heard{"EOpticCable.s_Sneaking.BeginState", "61 08 20 o:FisherEquipement.Play_CamEspionRun 24 00 16", "cpp:OpticCableSound"};

// ---- Crouching

Native g_crouch{"OpticCableCrouch", [](Frame& f) {  // for: PlayAnimOnly(AWaitCrouchIn,, 0.1), where he stands
    const Ref pawn = Get<Ref>(f.self, "EPawn"), cable = CableOf(f.self);
    if (cable) g_cable[cable].stood = true;
    Set(pawn, "bWantsToCrouch", true);
    Call(pawn, "Crouch", {false});
    Call(pawn, "PlayAnimOnly", {Get<Name>(pawn, "AWaitCrouchIn"), kSkip, 0.1f});
}};
void Stand(Ref pc) {
    const Ref pawn = Get<Ref>(pc, "EPawn");
    Set(pawn, "bWantsToCrouch", false);
    Call(pawn, "UnCrouch", {false});
}
bool Stood(Ref pc) {  // and forgets it
    const Ref cable = CableOf(pc);
    if (!cable) return false;
    const bool stood = g_cable[cable].stood;
    g_cable[cable].stood = false;
    return stood;
}
Native g_stand{"OpticCableStand", [](Frame& f) {  // for the condition of standing up: not EPawn.bIsCrouched
    const bool stood = Stood(f.self);
    if (stood) Stand(f.self);
    f.Return(stood || !Get<bool>(f.self, "EPawn.bIsCrouched"));
}};
Patch g_down{"EPlayerController.s_OpticCable",
             "19 01 p:EPlayerController.EPawn @1A 00 1B n:PlayAnimOnly 19 01 p:EPlayerController.EPawn @5 04 01 p:EPawn.AWaitCrouchIn 0B "
             "1E f:0.1 16",
             "cpp:OpticCableCrouch"};
Patch g_up{"EPlayerController.s_OpticCable", "07 @17F 81 19 01 p:EPlayerController.EPawn @6 04 2D 01 p:Pawn.bIsCrouched 16",
           "07 @17F cpp:OpticCableStand"};

// ---- Leaving

Tick g_tick{[](const Moment& m) {
    const Ref pc = Player();
    if (!pc || m.paused || !Get<int>(pc, "bDuck") || Get<bool>(pc, "bStopInput") || !InState(pc, "s_OpticCable")) return;
    Set(pc, "bDuck", 0);
    const Ref cable = CableOf(pc);
    if (cable && !Get<bool>(pc, "bInTransition") && InState(cable, "s_Sneaking")) Call(cable, "Use");
}};

Hook g_cinematic{"EPlayerController.ProcessToggleCinematic", [](Frame& f) {
    f.Original();
    if (!f.In("s_OpticCable")) return;
    Call(f.self, "Exit");
    if (Stood(f.self)) Stand(f.self);
    Call(Get<Ref>(f.self, "EPawn"), "SetPhysics", {1});
    Set(f.self, "bInTransition", false);
    GotoState(f.self, "s_PlayerWalking");
}};

}  // namespace
