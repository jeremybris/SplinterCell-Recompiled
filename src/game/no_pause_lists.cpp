// The game goes on while the list of interactions or the quick inventory is open, and the camera can be moved, from Enhanced SC
// (MIT, (c) 2026 Joshhhuaaa; EGameInteraction.uc, s_GameInteractionMenu; EQInvHUD.uc, s_QDisplay: bInteractionPause). Sam stands
// still meanwhile. Option to have the console's pause back.
// What the pause saw to has to be seen to here: the list changes while it is open, Sam can die or lose the control in it, and
// the buttons that go through the list must do nothing else.
#include <algorithm>

#include "common/enhanced.h"
#include "gadgets.h"

namespace {

using namespace gadgets;

enhanced::Option g_pause{"GAMEPLAY", "lists_pause", "INTERACTIONS AND INVENTORY PAUSE", false};

enum Action { kPress = 1, kHold, kRelease, kAxis };

bool g_box, g_quick;  // open, without the pause
bool g_skip;          // the next SetPause is not wanted
Ref g_chosen;         // in the box, only compared with what is in the list

OnLevel g_level{[](bool) { g_box = g_quick = g_skip = false, g_chosen = 0; }};

Hook g_set{"PlayerController.SetPause", [](Frame& f) {
    if (g_skip) {
        g_skip = false;
        return f.Return(true);
    }
    f.Original();
}};

// ---- The list of interactions

Ref Chosen(Ref pc) {
    const int at = Get<int>(pc, "IManager.SelectedInteractions");
    if (at < 0 || at >= Count(pc, "IManager.Interactions")) return 0;
    return Get<Ref>(pc, "IManager.Interactions[" + std::to_string(at) + "]");
}

Hook g_open{"EGameInteraction.s_GameInteractionMenu.BeginState", [](Frame& f) {
    g_box = g_skip = !g_pause.On();
    f.Original();
    g_skip = false;
    if (g_box) g_chosen = Chosen(Get<Ref>(f.self, "EPC"));
}};
Hook g_close{"EGameInteraction.s_GameInteractionMenu.EndState", [](Frame& f) {
    g_skip = g_box;  // the first thing it does; what is chosen starts after it and may pause the game itself
    g_box = false;
    f.Original();
    g_skip = false;
}};

void CloseBox(Ref pc, Ref box) {
    // closing it does what is chosen: the entry to leave does nothing
    const Ref leave = Get<Ref>(box, "ExitInteraction");
    const int count = Count(pc, "IManager.Interactions");
    int at = 0;
    for (int i = 0; i < count; ++i)
        if (Get<Ref>(pc, "IManager.Interactions[" + std::to_string(i) + "]") == leave) at = i;
    if (!count) {  // cannot be: the entry to leave is there as long as the box is
        return;
    }
    Set(pc, "IManager.SelectedInteractions", at);
    Set(box, "bInteracting", false);
    GotoState(box, "None");
}

// what was chosen stays chosen when others come and go
void Follow(Ref pc) {
    const Ref now = Chosen(pc);
    if (now && now == g_chosen) return;
    const int count = Count(pc, "IManager.Interactions");
    for (int i = 0; g_chosen && i < count; ++i) {
        if (Get<Ref>(pc, "IManager.Interactions[" + std::to_string(i) + "]") != g_chosen) continue;
        Set(pc, "IManager.SelectedInteractions", i);
        return;
    }
    Set(pc, "IManager.SelectedInteractions", std::clamp(Get<int>(pc, "IManager.SelectedInteractions"), 0, count - 1));
    g_chosen = Chosen(pc);
}

Hook g_keys{"EGameInteraction.s_GameInteractionMenu.KeyEvent", [](Frame& f) {
    if (!g_box) return f.Original();
    const int action = f.Get<int>("Action"), key = f.Get<int>("Key");
    const Ref pc = Get<Ref>(f.self, "EPC");
    if (action == kAxis || (action == kRelease && key != 202 && key != 13)) return f.Return(false);  // the camera; buttons let go
    Follow(pc);
    f.Original();
    if (g_box) g_chosen = Chosen(pc);
}};

// A in the quick inventory is not one for the list of interactions
Hook g_first{"EGameInteraction.KeyEvent", [](Frame& f) {
    if (g_quick) return f.Return(false);
    f.Original();
}};

// ---- The quick inventory

Hook g_shown{"EQInvHUD.s_QDisplay.Timer", [](Frame& f) {
    const bool wanted = !g_pause.On();
    g_skip = wanted;
    f.Original();
    g_quick = wanted && !g_skip;  // it came to the pause
    g_skip = false;
}};
Hook g_hidden{"EQInvHUD.s_QDisplay.EndState", [](Frame& f) {
    g_skip = g_quick;
    g_quick = false;
    f.Original();
    g_skip = false;
}};
Hook g_quick_keys{"EchelonMainHUD.QuickInventory.KeyEvent", [](Frame& f) {
    const bool open = g_quick;
    f.Original();
    if (open && (f.Get<int>("Action") == kPress || f.Get<int>("Action") == kHold)) f.Return(true);
}};

void CloseQuick(Ref pc) {
    const Ref hud = Get<Ref>(pc, "myHUD"), quick = hud ? Get<Ref>(hud, "QuickInvAndCurrentItems") : 0;
    if (!quick || !InState(quick, "s_QDisplay")) return void(g_quick = false);
    GotoState(quick, "None");
    if (InState(hud, "QuickInventory")) Call(hud, "GotoState", {Call(hud, "RestoreState").Get<Name>()});
}

// ---- Both

Hook g_input{"PlayerInput.PlayerInput", [](Frame& f) {
    f.Original();
    if (!g_box && !g_quick) return;
    const Ref pc = OuterOf(f.self);
    Set(pc, "aStrafe", 0.0f);
    Set(pc, "aForward", 0.0f);
    for (const char* button : {"bFire", "bAltFire", "bJump", "bDuck"}) Set(pc, button, 0);
}};

Tick g_tick{[](const Moment& m) {
    if ((!g_box && !g_quick) || m.paused) return;
    const Ref pc = Player();
    if (!pc) return;
    const bool lost = !Alive(Get<Ref>(pc, "EPawn")) || Get<bool>(pc, "bStopInput");
    if (g_quick && (lost || !Call(pc, "CanAccessQuick").Get<bool>())) CloseQuick(pc);
    if (!g_box) return;
    const Ref box = Get<Ref>(pc, "egi");
    if (!InState(box, "s_GameInteractionMenu")) return void(g_box = false);
    if (lost || Count(pc, "IManager.Interactions") <= 1 || !Call(pc, "CanInteract").Get<bool>()) CloseBox(pc, box);
    else Follow(pc);
}};

// before his interaction is ended and he is dead
Hook g_dead{"EPlayerController.PawnDied", [](Frame& f) {
    if (g_quick) CloseQuick(f.self);
    if (g_box) CloseBox(f.self, Get<Ref>(f.self, "egi"));
    f.Original();
}};

}  // namespace
