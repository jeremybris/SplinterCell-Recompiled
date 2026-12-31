// Back to the wall, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EPlayerController.uc, s_PlayerBTWBase and s_PlayerBTWTargeting)
#include "script.h"

namespace {

using script::Get;
using script::Ref;

bool Settled(Ref player) { return !Get<bool>(player, "bInTransition") && !Get<bool>(player, "bInGunTransition"); }

// The quick inventory, which could not be opened there. Aiming round the corner is always with the pistol, for which the game
// has none anywhere.
script::Hook g_quick{"EPlayerController.CanAccessQuick", [](script::Frame& f) {
    f.Original();
    if (f.In("s_PlayerBTW") || f.In("s_PlayerBTWMove") || f.In("s_PlayerBTWPeek")) f.Return(Settled(f.self));
}};

// A weapon taken from Sam while he aims round the corner is put down first, as when he aims anywhere else.
script::Hook g_lost{"EPlayerController.NotifyLostInventoryItem", [](script::Frame& f) {
    if (f.In("s_PlayerBTWTargeting")) {
        script::Set(f.self, "bFire", 0);
        const Ref item = f.Get<Ref>("Item");
        if (item && item == Get<Ref>(f.self, "EPawn.HandItem")) script::Call(f.self, "ProcessScope");
    }
    f.Original();
}};

// The button that puts Sam's back to the wall also takes him off it while he aims. It reloads too: that comes first if there is
// something to reload.
script::Hook g_leave{"EPlayerController.s_PlayerBTWTargeting.ProcessWorldInteract", [](script::Frame& f) {
    const Ref gun = Get<Ref>(f.self, "ActiveGun");
    const int clip = Get<int>(gun, "ClipAmmo");
    if (!gun || (clip < Get<int>(gun, "ClipMaxAmmo") && clip < Get<int>(gun, "Ammo"))) return f.Original();
    if (!Settled(f.self)) return;
    script::Set(f.self, "JumpLabelPrivate", script::Name("Release"));
    script::Call(f.self, "ProcessScope");
}};

}  // namespace
