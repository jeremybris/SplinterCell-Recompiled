// AIMING FROM THE WALL STAYS: with his back to a wall Sam aims around the corner until the weapon key is pressed again, instead of
// for as long as the move key towards the corner is held.
//
// From Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EPlayerController.uc, bToggleBTWTargeting in s_PlayerBTWTargeting.PlayerMove).
#include "common/enhanced.h"
#include "script.h"

namespace {

enhanced::Option g_stays{"CONTROLS", "toggle_wall_aim", "AIMING FROM THE WALL STAYS", true};

bool g_moving = false, g_held = false;

// The function goes back to the wall by ProcessScope, as the weapon key does: first where there is no wall any more, with
// JumpLabelPrivate at Release, and then when the move key is up. Only the second is left out.
script::Hook g_move{"EPlayerController.s_PlayerBTWTargeting.PlayerMove", [](script::Frame& f) {
    if (!g_stays.On()) return f.Original();
    g_moving = true;
    g_held = false;
    f.Original();
    g_moving = false;
    if (!g_held) return;
    using script::Name;
    script::Call(script::Get<script::Ref>(f.self, "EPawn"), "PlayBTW",
                 {Name("BackCrSpNtL"), Name("BackCrSpNtR"), Name("BackStSpNtL"), Name("BackStSpNtR"), script::Get<bool>(f.self, "m_BTWSide"),
                  1.0f, 0.0f});
}};

script::Hook g_back{"EPlayerController.s_PlayerBTWTargeting.ProcessScope", [](script::Frame& f) {
    if (g_moving && !(script::Get<script::Name>(f.self, "JumpLabelPrivate") == script::Name("Release"))) {
        g_held = true;
        return;
    }
    f.Original();
}};

}  // namespace
