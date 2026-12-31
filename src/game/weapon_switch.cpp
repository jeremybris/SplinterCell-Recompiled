// Another weapon or gadget while a weapon is drawn, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EQInvHUD.uc, HandleItemSelection;
// EPlayerController.uc, CanAccessQuick and the label SwitchWeapon). The game opens the quick inventory with the SC-20K drawn only,
// and offers nothing in it but what the SC-20K fires. Here the pistol has it too and all of it can be chosen: the drawn weapon is
// put away by its own animation, the other is drawn by its own; a gadget ends the aiming first, as it is used without it.
#include <string>

#include "script.h"

namespace {

using script::Get;
using script::Ref;

struct Switch {
    enum { kNot, kAway, kDrawn, kGadget } now = kNot;
    Ref item = 0;
    script::Name state;
    float time = 0;
} g_switch;

bool Aiming(const script::Name& state) {
    const std::string s = state.Text();
    return s == "s_FirstPersonTargeting" || s == "s_RappellingTargeting" || s == "s_SplitTargeting";
}
script::Name StateOf(Ref o) { return script::Call(o, "GetStateName").Get<script::Name>(); }
bool IsA(Ref o, const char* cls) { return script::Call(o, "IsA", {script::Name(cls)}).Get<bool>(); }
Ref Bag(Ref player) { return Get<Ref>(player, "EPawn.FullInventory"); }

void CanOpen(script::Frame& f) {
    f.Original();
    if (!Aiming(StateOf(f.self))) return;
    f.Return(g_switch.now == Switch::kNot && Get<Ref>(f.self, "ActiveGun") && !Get<bool>(f.self, "bInTransition") &&
             !Get<bool>(f.self, "bInGunTransition") && !Get<bool>(f.self, "bLockedCamera"));
}
script::Hook g_ground{"EPlayerController.s_Targeting.CanAccessQuick", CanOpen};
script::Hook g_rope{"EPlayerController.s_RappellingTargeting.CanAccessQuick", CanOpen};

script::Hook g_shown{"EQInvHUD.IsCategoryAvailable", [](script::Frame& f) {
    if (!Aiming(StateOf(Get<Ref>(f.self, "EPC")))) return f.Original();
    f.Return(script::Call(Get<Ref>(f.self, "PCInventory"), "GetNbItemInCategory", {f.Get<int>("cat")}).Get<int>() > 0);
}};

script::Hook g_chosen{"EQInvHUD.s_QDisplay.KeyEvent", [](script::Frame& f) {
    const Ref player = Get<Ref>(f.self, "EPC"), bag = Get<Ref>(f.self, "PCInventory");
    if (f.Get<int>("Action") != 3 || f.Get<std::string>("Key") != "QuickInventory" || !Aiming(StateOf(player))) return f.Original();
    const int category = Get<int>(f.self, "CurrentCategory"), number = Get<int>(f.self, "CurrentItem");
    const bool tapped = category == -1 || number == -1;
    Ref item = 0;
    if (!tapped) {
        const int c = script::Call(f.self, "GetCategory", {category}).Get<int>();
        item = script::Call(bag, "GetItemInCategory", {c, number + 1}).Get<Ref>();
    } else if (Get<bool>(f.self, "bPreviousConfig")) {
        item = Get<Ref>(bag, "PreviousEquipedItem");
    }
    // what the weapon fires is only made ready
    if (item && (IsA(item, "ESecondaryAmmo") || IsA(item, "EAbstractGoggle"))) return f.Original();
    script::Set(f.self, "CurrentCategory", -1);  // so that it does no more than close
    script::Set(f.self, "bPreviousConfig", false);
    f.Original();
    const Ref gun = Get<Ref>(player, "ActiveGun");
    if (!item || item == gun || !script::Call(bag, "Possesses", {item}).Get<bool>()) return;
    g_switch = {Switch::kAway, item, StateOf(player), 0};
    script::Set(player, "bFire", 0);
    if (item == Get<Ref>(player, "MainGun") || item == Get<Ref>(player, "HandGun")) {
        script::Call(Get<Ref>(player, "myHUD"), "NormalView");
        script::Call(player, "SheathWeapon");
    } else {
        g_switch.now = Switch::kGadget;
        script::Call(player, "ProcessScope");
    }
}};

script::Tick g_go_on{[](const script::Moment& m) {
    if (g_switch.now == Switch::kNot || m.paused) return;
    const Ref player = script::Player(), sam = script::PlayerPawn();
    g_switch.time += m.seconds;
    if (!player || !sam || Get<int>(sam, "Health") <= 0 || g_switch.time > 4 || !script::Call(Bag(player), "Possesses", {g_switch.item}).Get<bool>()) {
        g_switch = {};
        return;
    }
    const std::string state = StateOf(player).Text();
    const bool settled = !Get<bool>(player, "bInTransition") && !Get<bool>(player, "bInGunTransition");
    if (g_switch.now == Switch::kGadget) {
        if (!settled || state == g_switch.state.Text()) return;
        if (state == "s_PlayerWalking" || state == "s_Rappelling" || state == "s_Split") script::Call(Bag(player), "SetSelectedItem", {g_switch.item});
        g_switch = {};
        return;
    }
    if (state != g_switch.state.Text()) {  // he was hit, grabbed, sent elsewhere: that has put the weapon away
        g_switch = {};
        return;
    }
    script::Set(player, "bFire", 0);
    if (!settled) return;
    if (g_switch.now == Switch::kAway) {
        script::Call(Bag(player), "SetSelectedItem", {g_switch.item});
        script::Call(player, "DrawWeapon");
        g_switch.now = Switch::kDrawn;
    } else {
        script::Call(Get<Ref>(player, "myHUD"), "Slave", {Get<Ref>(player, "ActiveGun")});
        g_switch = {};
    }
}};
script::OnLevel g_fresh{[](bool) { g_switch = {}; }};

}  // namespace
