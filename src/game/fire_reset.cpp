// A save keeps the buttons that were held when it was made: loaded, Sam shot on without a finger on the trigger, until it was
// pressed and let go again. Now a load begins with all of them up.
//
// From Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EPlayerController.uc, ResetInputButtons). What it does on pause is not needed
// here: the game hears of the release while its menu is open.
#include "script.h"

namespace {

script::OnLevel g_level{[](bool from_save) {
    if (!from_save) return;
    const script::Ref player = script::Player();
    if (!player) return;
    for (const char* button : {"bFire", "bAltFire", "bDuck", "bJump", "bDPadUp", "bDPadDown", "bDPadLeft", "bDPadRight", "bResetCamera"})
        if (script::Has(player, button)) script::Set(player, button, 0);
}};

}  // namespace
