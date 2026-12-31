// The quick inventory, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EQInvHUD.uc, s_QDisplay.KeyEvent and DrawCategory;
// src/features/inventory_sort.cpp):
// - it goes from the last item of a group to the first, and from the last group to the first;
// - on entering a group the first item is chosen, where the game chose none;
// - every group shows its items, not the chosen one alone;
// - items always stand in the same order, whatever the order they were found in.
#include <algorithm>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

#include "common/enhanced.h"
#include "core/host_file.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
#include "script.h"
#include "xdk/hle.h"

using namespace kernel;
using script::Get;
using script::Ref;
using script::Set;

namespace {

enhanced::Option g_all{"HUD", "inventory_all_groups", "ALL GROUPS IN THE INVENTORY", true};

int Items(Ref inventory, int group) { return script::Call(inventory, "GetNbItemInCategory", {group + 1}).Get<int>(); }  // group from 0
bool Available(Ref hud, int group) { return script::Call(hud, "IsCategoryAvailable", {group + 1}).Get<bool>(); }

script::Hook g_keys{"EQInvHUD.s_QDisplay.KeyEvent", [](script::Frame& f) {
    const std::string key = f.Get<std::string>("Key");
    auto is = [&](const char* a, const char* b, const char* c) {
        return !_stricmp(key.c_str(), a) || !_stricmp(key.c_str(), b) || !_stricmp(key.c_str(), c);
    };
    const int up = is("DPadUp", "AnalogUp", "MoveForward") ? 1 : is("DPadDown", "AnalogDown", "MoveBackward") ? -1 : 0;
    const int left = is("DPadLeft", "AnalogLeft", "StrafeLeft") ? 1 : is("DPadRight", "AnalogRight", "StrafeRight") ? -1 : 0;
    if (f.Get<int>("Action") != 1 || (!up && !left)) return f.Original();
    const Ref hud = f.self, inventory = Get<Ref>(hud, "PCInventory");
    f.Return(false);
    if (Get<bool>(hud, "bPreviousConfig")) {
        script::Call(hud, "Timer");  // opens it at once
        if (!f.In("s_QDisplay")) return;
    }
    const int old_group = Get<int>(hud, "CurrentCategory"), old_item = Get<int>(hud, "CurrentItem");
    int group = old_group, item = old_item;  // group -1: the package's name at the right end
    if (up) {
        const int count = group < 0 ? 0 : Items(inventory, group);
        if (count > 0) item = item < 0 ? (up > 0 ? 0 : count - 1) : (item + up + count) % count;
    } else {
        const int groups = script::Call(inventory, "GetNumberOfCategories").Get<int>();
        for (int i = 0; i <= groups; ++i) {
            group = (group + 1 + left + groups + 1) % (groups + 1) - 1;
            if (group < 0 || Available(hud, group)) break;
        }
        item = group < 0 ? -1 : std::min(std::max(old_item, 0), Items(inventory, group) - 1);
    }
    if (group == old_group && item == old_item) return;
    Set(hud, "CurrentCategory", group);
    Set(hud, "CurrentItem", item);
    script::Call(Get<Ref>(script::Player(), "Pawn"), "PlaySound", {script::FindObject("Sound", "Play_NavigatePackSac"), 3});
}};

// The game draws the group of CurrentCategory, and marks the item of CurrentItem in it
script::Hook g_groups{"EQInvHUD.DrawCategory", [](script::Frame& f) {
    if (g_all.On()) {
        const Ref hud = f.self, canvas = f.Get<Ref>("Canvas"), inventory = Get<Ref>(hud, "PCInventory");
        static bool inside = false;
        if (!inside) {
            inside = true;
            const int group = Get<int>(hud, "CurrentCategory"), item = Get<int>(hud, "CurrentItem");
            const int groups = script::Call(inventory, "GetNumberOfCategories").Get<int>();
            Set(hud, "CurrentItem", -1);
            for (int i = 0; i < groups; ++i) {
                if (i == group || !Available(hud, i)) continue;
                Set(hud, "CurrentCategory", i);
                script::Call(hud, "DrawCategory", {canvas});
            }
            Set(hud, "CurrentCategory", group);
            Set(hud, "CurrentItem", item);
            inside = false;
        }
    }
    f.Original();
}};

// ---- The order

// EInventory.InventoryList: one record for each class of item, itself the array of those items
struct Stack {
    uint32_t items;
    int32_t count, room;
};

// from the bottom of a group to its top
const char* const kOrder[] = {"EF2000", "ERingAirfoilRound", "EStickyShocker", "ESmokeGrenade", "EDiversionCamera", "EStickyCamera",
                              "EFn7", "ELockpick", "EDisposablePick", "EOpticCable", "ELaserMic", "ECameraJammer",
                              "EMedKit", "EFlare", "EChemFlare", "EFragGrenade", "EConcussionGrenade", "EWallMine"};

size_t Rank(const Stack& s) {
    if (s.count <= 0 || !s.items) return std::size(kOrder);
    const std::string name = script::PathOf(script::ClassOf(R32(s.items)));
    for (size_t i = 0; i < std::size(kOrder); ++i)
        if (!_stricmp(name.c_str(), kOrder[i])) return i;
    return std::size(kOrder);
}

script::Tick g_sort{[](const script::Moment&) {
    static uint32_t seen = 0;  // of the records when they were last put in order
    const Ref inventory = Get<Ref>(script::PlayerPawn(), "FullInventory");
    const script::Slot list = script::Look(inventory, "InventoryList");
    if (!list) return;
    const uint32_t at = R32(list.at);
    const int count = int(R32(list.at + 4));
    if (!at || count < 2 || count > 64) return;
    std::vector<Stack> stacks(static_cast<size_t>(count));
    const size_t size = stacks.size() * sizeof(Stack);
    std::memcpy(stacks.data(), HostPtr(at), size);
    uint32_t now = uint32_t(count);
    for (const Stack& s : stacks) now = now * 31 + s.items;
    if (now == seen) return;
    seen = now;
    // the records have to be what this takes them for
    const script::Slot second = script::Look(inventory, "InventoryList[1]");
    if (!second || second.at != at + sizeof(Stack)) return;
    if (std::is_sorted(stacks.begin(), stacks.end(), [](const Stack& a, const Stack& b) { return Rank(a) < Rank(b); })) return;
    std::stable_sort(stacks.begin(), stacks.end(), [](const Stack& a, const Stack& b) { return Rank(a) < Rank(b); });
    std::memcpy(HostPtr(at), stacks.data(), size);
    now = uint32_t(count);
    for (const Stack& s : stacks) now = now * 31 + s.items;
    seen = now;
}};

}  // namespace
