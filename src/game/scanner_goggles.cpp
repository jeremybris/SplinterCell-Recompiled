// Sam puts his goggles up for the scanner of a retina, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EPlayerController.uc,
// s_RetinalScanner; EGoggle.uc, ForceGoggleUp). He held them before the eye it reads.
#include "gadgets.h"

namespace {

using namespace gadgets;

Native g_raise{"GogglesUpForScanner", [](Frame& f) {
    Call(Get<Ref>(f.self, "EPawn"), "SetPhysics", {1});
    const Ref goggle = Get<Ref>(f.self, "Goggle");
    if (goggle && Get<int>(goggle, "CurrentMode") != 5 && InState(goggle, "GoggleDown")) Call(goggle, "SwitchGoggle", {5});
}};
// the statement before the one that starts the look into the scanner: EPawn.SetPhysics(PHYS_Walking)
Patch g_patch{"EPlayerController.s_RetinalScanner", "19 01 p:EPlayerController.EPawn @5 00 6F 82 24 01 16",
              "cpp:GogglesUpForScanner"};

}  // namespace
