// START pauses the game's own scenes too: the state its screen is in then had no pause menu.
//
// From Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EchelonMainHUD.uc, s_Cinematic.FullInventory).
#include "script.h"

namespace {

using script::Ref;

// What was on the screen before the scene is kept in the two variables that the pause menu keeps its own in: they have to come
// back when it closes, or the screen stays in the scene's state after it.
struct Kept {
    bool held = false;
    script::Name state;
    Ref master = 0;
};
Kept g_kept;
script::OnLevel g_level{[](bool) { g_kept = {}; }};

script::Hook g_start{"EchelonMainHUD.s_Cinematic.FullInventory", [](script::Frame& f) {
    const Ref general = script::Find("EMainHUD.FullInventory");
    if (!general) return f.Original();
    const Kept before{true, script::Get<script::Name>(f.self, "in_game_state_name"), script::Get<Ref>(f.self, "in_game_hud_master")};
    script::CallFunction(f.self, general);
    if (f.In("s_GameMenu")) g_kept = before;
}};

script::Hook g_close{"EchelonMainHUD.s_GameMenu.EndState", [](script::Frame& f) {
    f.Original();
    if (!g_kept.held) return;
    script::Set(f.self, "in_game_state_name", g_kept.state);
    script::Set(f.self, "in_game_hud_master", g_kept.master);
    g_kept = {};
}};

}  // namespace
