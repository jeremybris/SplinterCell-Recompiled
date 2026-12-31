// Doors, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EDoorInteraction.uc, EDoorStealthInteraction.uc, EDoorBreakLockInteraction.uc,
// EDoorOpticalInteraction.uc; EPlayerController.uc, s_OpenDoor):
//  - OPEN DOOR STEALTH is an entry of its own in the box, where the game wants the stick pulled back while OPEN DOOR is chosen
//  - the lock pick, a disposable pick and the optic cable are in the box too, when Sam has them and the door is one for them
//  - a drawn weapon is put away before the door is opened, and drawn again after it, but not after a peek
//  - Sam goes to his own side of the door when someone else is using it
//
// The further entries are objects of the game's own class for a door, which only stand in the box: choosing one is choosing the
// door's own with something else to do.
#include <string>
#include <utility>

#include "common/enhanced.h"
#include "script.h"

namespace {

using script::Get;
using script::Ref;

enhanced::Option g_box{"GAMEPLAY", "door_box_gadgets", "PICKS AND CABLE IN DOOR BOX", true};

enum Kind { kDoor, kStealth, kDisposable, kCable, kKinds };
constexpr int kFirst = 5000;  // the door's priority. The box shows the smallest first
script::Store<int> g_kind{"door_entry", script::kSaved};

struct Entries {
    Ref of[kKinds] = {};
};
script::Store<Entries> g_entries{"door_entries"};  // of a door's own
bool g_making = false;

int KindOf(Ref o) {
    const int* k = g_kind.Find(o);
    return k ? *k : kDoor;
}
bool IsDoor(Ref o) { return script::PathOf(script::ClassOf(o)) == "EDoorInteraction"; }
bool Alive(Ref o) { return o && !Get<bool>(o, "bDeleteMe"); }
Ref Item(Ref player, const char* cls) {
    return script::Call(Get<Ref>(player, "EPawn.FullInventory"), "GetItemByClass", {script::Name(cls)}).Get<Ref>();
}
bool Pickable(Ref door) { return Get<bool>(door, "Locked") && !script::Call(door, "HasSpecialOpener").Get<bool>(); }
bool In(Ref o, const char* state) { return script::Call(o, "GetStateName").Get<script::Name>().Text() == state; }

void Manage(Ref player, const char* what, Ref entry) { script::Call(Get<Ref>(player, "IManager"), what, {entry}); }

void Remove(Ref main) {
    Entries* e = g_entries.Find(main);
    if (!e) return;
    for (Ref& o : e->of) {
        if (!o) continue;
        const Ref player = Get<Ref>(o, "InteractionPlayerController");
        if (player) Manage(player, "RemoveInteractionObj", o);
        // the one in use goes when Sam is next away from a door
        if (player && Get<Ref>(player, "Interaction") == o) continue;
        script::Call(o, "Destroy");
        o = 0;
    }
}

// after the game has seen that the door can be used
void Show(Ref main) {
    const Ref player = Get<Ref>(main, "InteractionPlayerController"), door = Get<Ref>(main, "MyDoor"), knob = Get<Ref>(main, "Owner");
    if (!player || !door || !knob) return Remove(main);
    const bool locked = Get<bool>(door, "Locked"), walking = In(player, "s_PlayerWalking");
    bool wanted[kKinds] = {};
    wanted[kStealth] = !locked && Get<bool>(door, "Usable", true);
    if (g_box.On()) {
        const bool pickable = Pickable(door);
        wanted[kDisposable] = walking && pickable && Item(player, "EDisposablePick");
        wanted[kCable] = walking && !Get<bool>(door, "NoOpticCable") && Item(player, "EOpticCable");
        if (locked && !(walking && pickable && Item(player, "ELockpick"))) Manage(player, "RemoveInteractionObj", main);
    }
    Entries& e = g_entries[main];
    for (int k = kStealth; k < kKinds; ++k) {
        Ref& o = e.of[k];
        if (o && !wanted[k]) {
            Manage(player, "RemoveInteractionObj", o);
        } else if (wanted[k]) {
            if (!o) {
                g_making = true;
                o = script::Spawn("EDoorInteraction", main, knob, Get<script::Vector>(main, "Location"));
                g_making = false;
                if (!o) continue;
                g_kind[o] = k;
                script::Call(o, "SetCollision", {false, false, false});
                script::Set(o, "iPriority", kFirst + k);
            }
            script::Set(o, "InteractionPlayerController", player);
            Manage(player, "AddInteractionObj", o);
        }
    }
}

script::Hook g_touch{"EInteractObject.Touch", [](script::Frame& f) {
    if (!IsDoor(f.self)) return f.Original();
    if (g_making || KindOf(f.self) != kDoor) return;
    f.Original();
    if (Get<bool>(f.Get<Ref>("Other"), "bIsPlayerPawn")) Show(f.self);
}};
script::Hook g_untouch{"EInteractObject.UnTouch", [](script::Frame& f) {
    if (IsDoor(f.self) && Get<Ref>(f.self, "InteractionPlayerController") && Get<bool>(f.Get<Ref>("Other"), "bIsPlayerPawn")) Remove(f.self);
    f.Original();
}};
script::Hook g_gone{"EInteractObject.Destroyed", [](script::Frame& f) {
    if (IsDoor(f.self) && KindOf(f.self) == kDoor) Remove(f.self);
    f.Original();
}};
// those of a save made beside a door: they are made again
script::OnLevel g_loaded{[](bool from_save) {
    if (!from_save) return;
    const Ref in_use = Get<Ref>(script::Player(), "Interaction");
    for (const Ref o : script::Actors("EDoorInteraction"))
        // or by the door's own, if what we keep beside the save is lost
        if (const Ref main = Get<Ref>(o, "Owner.Interaction"); (KindOf(o) != kDoor || (main && main != o)) && o != in_use) script::Call(o, "Destroy");
}};

std::string Text(Ref o, const char* section, const std::string& key) {
    return script::Call(o, "Localize", {section, key, "Localization\\HUD"}).Get<std::string>();
}
script::Hook g_text{"EDoorInteraction.GetDescription", [](script::Frame& f) {
    const int kind = KindOf(f.self);
    const Ref player = Get<Ref>(f.self, "InteractionPlayerController"), door = Get<Ref>(f.self, "MyDoor");
    const char* cls = kind == kDisposable ? "EDisposablePick" : kind == kCable ? "EOpticCable" : nullptr;
    if (kind == kDoor && g_box.On() && player && door && Pickable(door)) cls = "ELockpick";
    if (cls) {
        const Ref item = player ? Item(player, cls) : 0;
        return f.Return(item ? Text(f.self, "InventoryItem", Get<std::string>(item, "ItemName")) : std::string());
    }
    f.Return(Text(f.self, "Interaction", kind == kStealth ? "Door1" : "Door0"));
}};

// ---- What they do

bool g_as_the_game = false;
void Open(Ref player, Ref main, bool stealth) {
    const float stick = Get<float>(player, "aForward");
    script::Set(player, "aForward", stealth ? -1.0f : 0.0f);
    g_as_the_game = true;
    script::Call(main, "InitInteract", {player});
    g_as_the_game = false;
    script::Set(player, "aForward", stick);
    if (stealth) script::Set(player, "JumpLabel", script::Name("None"));
}

// With a weapon drawn: Sam lowers it as he always does, opens the door and draws it again.
struct Armed {
    enum { kNot, kLowering, kOpening } now = kNot;
    Ref main = 0;
    bool stealth = false;
    float time = 0;
} g_armed;

void Begin(Ref player, Ref main, bool stealth) {
    if (!In(player, "s_FirstPersonTargeting") || Get<int>(player, "EPawn.WeaponStance") == 0) return Open(player, main, stealth);
    script::Set(player, "bFire", 0);
    script::Call(player, "KillPawnSpeed");
    script::Call(player, "ProcessScope");
    if (In(player, "s_PlayerWalking")) g_armed = {Armed::kLowering, main, stealth, 0};
}

struct Used {
    Ref cable = 0, before = 0;
} g_cable;  // taken into the hand for a door, and what was in it
Ref g_pick = 0;

void Start(Ref player, Ref entry, Ref door) {  // the optic cable, before the door
    script::Set(player, "Interaction", Ref(0));
    const Ref bag = Get<Ref>(player, "EPawn.FullInventory"), cable = Item(player, "EOpticCable");
    const Ref before = script::Call(bag, "GetSelectedItem").Get<Ref>();
    if (cable && cable != before) script::Call(bag, "SetSelectedItem", {cable});
    if (!cable || Get<Ref>(player, "EPawn.HandItem") != cable || Get<bool>(door, "bOpening") || Get<bool>(door, "bClosing"))
        return script::GotoState(player, "s_PlayerWalking");
    if (cable != before) g_cable = {cable, before};
    script::Set(cable, "Door", door);
    script::Call(cable, "GetOpticStart");
    script::GotoState(player, "s_OpticCable");
}

script::Hook g_chosen{"EDoorInteraction.InitInteract", [](script::Frame& f) {
    const Ref player = f.Get<Ref>("Instigator"), door = Get<Ref>(f.self, "MyDoor");
    if (g_as_the_game || !door || !Get<bool>(player, "bIsPlayer")) return f.Original();
    const Ref main = Get<Ref>(f.self, "Owner.Interaction");
    const int kind = KindOf(f.self);
    if (kind == kDoor && g_box.On() && Pickable(door)) {
        if (const Ref pick = Item(player, "ELockpick")) return void(script::CallFunction(pick, script::Find("ELockpick.s_Selected.Use")));
    }
    if (kind == kDoor) return Begin(player, f.self, false);
    if (kind == kStealth) return main ? Begin(player, main, true) : void();
    if (kind == kDisposable) {
        const Ref pick = Item(player, "EDisposablePick");
        if (!pick) return;
        // the last statements of its Use hand the next one to Sam, who has something else there
        g_pick = pick == Get<Ref>(player, "EPawn.HandItem") ? 0 : pick;
        return void(script::CallFunction(pick, script::Find("EDisposablePick.s_Selected.Use")));
    }
    // The cable: s_PickLock brings Sam before the lock and then calls this again.
    if (In(player, "s_PickLock") && Get<Ref>(player, "Interaction") == f.self) return Start(player, f.self, door);
    script::Set(player, "Interaction", f.self);
    script::GotoState(player, "s_PickLock", "Begin");
}};
script::Hook g_over{"EDoorInteraction.PostInteract", [](script::Frame& f) {
    if (KindOf(f.self) == kDoor) return f.Original();
    script::Set(f.Get<Ref>("Instigator"), "Interaction", Ref(0));
}};
script::Hook g_fire{"EPlayerController.s_PickLock.ProcessFire", [](script::Frame& f) {
    const Ref o = Get<Ref>(f.self, "Interaction");
    if (!o || !IsDoor(o)) f.Original();  // else he is on his way with the cable
}};
script::Hook g_used{"EInventoryItem.ProcessUseItem", [](script::Frame& f) {
    if (!g_pick || f.self != g_pick) return f.Original();
    g_pick = 0;
    script::Call(Get<Ref>(f.self, "Controller.Pawn.FullInventory"), "RemoveItem", {f.self, 1});
}};

// each to his own side
script::Hook g_side{"EDoorInteraction.SetInteractLocation", [](script::Frame& f) {
    const bool left = Get<bool>(f.self, "LeftSideInteraction");
    const Ref door = Get<Ref>(f.self, "MyDoor");
    if (door) script::Set(f.self, "LeftSideInteraction", script::Call(door, "GetPawnSide", {f.Get<Ref>("InteractPawn")}).Get<int>() == 0);
    f.Original();
    script::Set(f.self, "LeftSideInteraction", left);
}};

script::Tick g_tick{[](const script::Moment& m) {
    if (m.paused) return;
    const Ref player = script::Player(), sam = script::PlayerPawn();
    if (!player || !sam) return;
    if (g_cable.cable && !In(player, "s_OpticCable")) {
        const Ref bag = Get<Ref>(sam, "FullInventory");
        const Used used = std::exchange(g_cable, {});
        if (Alive(used.cable) && script::Call(bag, "GetSelectedItem").Get<Ref>() == used.cable) {
            if (Alive(used.before) && script::Call(bag, "Possesses", {used.before}).Get<bool>()) script::Call(bag, "SetSelectedItem", {used.before});
            else script::Call(bag, "UnEquipItem", {used.cable});
        }
    }
    if (g_armed.now == Armed::kNot) return;
    g_armed.time += m.seconds;
    const bool walking = In(player, "s_PlayerWalking"), settled = !Get<bool>(player, "bInTransition") && !Get<bool>(player, "bInGunTransition");
    if (g_armed.now == Armed::kLowering) {
        const Ref main = g_armed.main;
        if (!walking || g_armed.time > 2 || !Alive(main) || !IsDoor(main) || !Get<Ref>(main, "InteractionPlayerController")) {
            g_armed = {};
        } else if (settled && Get<int>(sam, "WeaponStance") == 0) {
            const bool stealth = g_armed.stealth;
            g_armed = {};
            if (!stealth) g_armed.now = Armed::kOpening;
            Open(player, main, stealth);
        }
    } else if (!In(player, "s_OpenDoor")) {
        if (walking && !settled && g_armed.time < 1) return;
        g_armed = {};
        if (walking && Get<int>(sam, "Health") > 0) script::Call(player, "OnGroundScope");
    }
}};
script::OnLevel g_fresh{[](bool) { g_armed = {}, g_cable = {}, g_pick = 0; }};

}  // namespace
