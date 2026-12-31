// QUICK INVENTORY STAYS OPEN: a press opens it and another closes it, instead of holding the key; INTERACTION takes the item too.
// And the two keys PREVIOUS GADGET and NEXT GADGET, which go through what Sam carries without opening it, or with the rifle in
// his hands through what its launcher can fire.
//
// From Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EQInvHUD.uc, s_QDisplay.KeyEvent, CheckNextWeapon and CheckPreviousWeapon;
// EPlayerController.uc, NextGadget and PreviousGadget).
#include <algorithm>
#include <string>
#include <vector>

#include "common/bindings.h"
#include "common/controls.h"
#include "common/enhanced.h"
#include "gadgets.h"
#include "script.h"
#include "unreal.h"

namespace {

using script::Ref;

enhanced::Option g_stays{"CONTROLS", "toggle_quick_inventory", "QUICK INVENTORY STAYS OPEN", false};

constexpr int kPress = 1, kRelease = 3;

// its own function takes the item and closes when the key is let go
void Close(script::Frame& f) {
    f.Set("Key", "QuickInventory");
    f.Set("Action", kRelease);
    f.Original();
    f.Return(true);  // not for the world as well
}

// What the screen hands on to the quick inventory's own KeyEvent, so that all that hooks that one (weapon_switch.cpp) hears of the
// key as it is meant here
script::Hook g_keys{"EchelonMainHUD.QuickInventory.KeyEvent", [](script::Frame& f) {
    const Ref quick = script::Get<Ref>(f.self, "QuickInvAndCurrentItems");
    if (!g_stays.On() || !quick) return f.Original();
    const std::string key = f.Get<std::string>("Key");
    const int action = f.Get<int>("Action");
    if (unreal::Same(key, "QuickInventory")) {
        if (action == kPress) return Close(f);
        if (action == kRelease) return f.Return(false);
    }
    if (unreal::Same(key, "Interaction") && action == kPress && script::Get<int>(quick, "CurrentCategory") != -1 &&
        script::Get<int>(quick, "CurrentItem") != -1)
        return Close(f);
    f.Original();
}};

Ref Selected(Ref inventory, int which) { return script::Call(inventory, "GetSelectedItem", {which}).Get<Ref>(); }

bool IsAny(Ref item, std::initializer_list<const char*> classes) {
    return std::any_of(classes.begin(), classes.end(), [&](const char* c) { return unreal::IsA(item, c); });
}

void Step(Ref player, int by) {
    if (script::Get<bool>(player, "bStopInput") || !script::Call(player, "CanAccessQuick").Get<bool>()) return;
    if (gadgets::Listing(player)) return;
    const std::string state = unreal::StateOf(player);
    if (unreal::Same(state, "s_PlayerSniping") || unreal::Same(state, "s_RappellingSniping") || unreal::Same(state, "s_SplitSniping")) return;
    const Ref inventory = script::Get<Ref>(player, "EPawn.FullInventory");
    if (!inventory) return;

    const bool drawn = script::Get<int>(player, "EPawn.WeaponStance") > 0;
    const Ref item = Selected(inventory, 0), ammo = Selected(inventory, 1);
    if (drawn && !unreal::IsA(item, "EMainGun")) return;
    const Ref now = drawn ? ammo : item;

    // in the order they have in the quick inventory
    std::vector<Ref> all;
    const int categories = drawn ? 1 : script::Call(inventory, "GetNumberOfCategories").Get<int>();
    for (int c = 1; c <= categories; ++c) {
        const int n = script::Call(inventory, "GetNbItemInCategory", {c}).Get<int>();
        for (int i = 1; i <= n; ++i) {
            const Ref one = script::Call(inventory, "GetItemInCategory", {c, i}).Get<Ref>();
            if (!one) continue;
            const bool shot = unreal::IsA(one, "ESecondaryAmmo");
            if (drawn ? shot && script::Get<int>(one, "Quantity") != 0 : !shot && !IsAny(one, {"EMedKit", "EAbstractGoggle"})) all.push_back(one);
        }
    }
    if (all.empty()) return;
    const auto at = std::find(all.begin(), all.end(), now);
    const int n = int(all.size());
    const int next = at == all.end() ? (by > 0 ? 0 : n - 1) : (int(at - all.begin()) + by + n) % n;
    if (all[size_t(next)] != now) script::Call(inventory, "SetSelectedItem", {all[size_t(next)]});
}

script::Tick g_tick{[](const script::Moment& m) {
    const bool back = controls::TakeAction(bindings::kPreviousGadget), on = controls::TakeAction(bindings::kNextGadget);
    if (back == on || m.paused) return;
    if (const Ref player = script::Player()) Step(player, on ? 1 : -1);
}};

}  // namespace
