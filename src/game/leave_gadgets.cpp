// Leaving what Sam is busy with, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; Echelon/EPlayerController.uc: PlayerMove and
// ProcessEndMission of s_Turret, s_KeyPadInteract, s_PickLock and s_UsingPalm, PawnDied; EAirCamera.uc: Tick):
// - CROUCH leaves the turret's computer, a keypad, a lift's panel, the lock pick and the view of a sticky camera, as FIRE
//   does. The optic cable's part is in optic_cable.cpp
// - the end of a mission closes the turret's computer, keypads and the view of a camera on the palm
// - death ends the interaction: a door, a keypad or a turret stayed in use without anybody
// - Sam who falls while he sees through a camera on his palm gets his own view back
#include "gadgets.h"

namespace {

using namespace gadgets;

bool Leave(Ref pc) {
    const Ref interaction = Get<Ref>(pc, "Interaction");
    if (!interaction) return false;
    Call(interaction, "PostInteract", {pc});
    return true;
}

// a code just typed is being checked: the keypad leaves by itself, and does it with what PostInteract clears
bool Checking(Ref pc) {
    const Ref pad = Get<Ref>(pc, "Interaction.Owner");
    return pad && Has(pad, "InputedCode") && (InState(pad, "s_AccessDenied") || InState(pad, "s_AccessGranted"));
}

void EveryFrame(const Moment& m) {
    const Ref pc = Player();
    if (!pc || m.paused || !PlayerPawn()) return;
    const bool palm = InState(pc, "s_UsingPalm");
    if (palm && Get<int>(pc, "EPawn.Physics") == 2) {
        Call(pc, "OnGroundScope");
        return;
    }
    if (!Get<int>(pc, "bDuck") || Get<bool>(pc, "bStopInput")) return;
    const bool turret = InState(pc, "s_Turret"), keypad = InState(pc, "s_KeyPadInteract");
    if (!turret && !keypad && !InState(pc, "s_PickLock")) return;
    Set(pc, "bDuck", 0);  // or Sam crouches as soon as he is out
    if (turret && Get<bool>(pc, "bInTransition")) return;
    if (keypad && Checking(pc)) return;
    // on his way to a door with the optic cable (doors.cpp): the state would be left with nothing to go on with
    if (unreal::IsA(Get<Ref>(pc, "Interaction"), "EDoorInteraction")) return;
    Leave(pc);
}
Tick g_tick{EveryFrame};

// The camera's own Tick looks at FIRE. The class of a camera that makes noises has CROUCH for them
void Camera(Frame& f) {
    const Ref pc = Get<Ref>(f.self, "EPC");
    if (pc && Get<int>(pc, "bDuck") && !Get<bool>(pc, "bStopInput") && !Has(f.self, "GazCloud")) {
        Set(pc, "bDuck", 0);
        Call(f.self, "GiveView", {true});
        return;
    }
    f.Original();
}
Hook g_stuck{"EAirCamera.S_Camera.Tick", Camera};
Hook g_flying{"EAirCamera.s_Flying.Tick", Camera};

Hook g_end{"EPlayerController.ProcessEndMission", [](Frame& f) {
    f.Original();
    if (f.In("s_Turret") || f.In("s_KeyPadInteract")) Leave(f.self);
    else if (f.In("s_UsingPalm")) Call(f.self, "OnGroundScope");
}};

Hook g_dead{"EPlayerController.PawnDied", [](Frame& f) {
    Leave(f.self);
    f.Original();
}};

}  // namespace
