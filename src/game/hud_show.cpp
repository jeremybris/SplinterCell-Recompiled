// Each part of the HUD can be hidden, and the HUD can stay while Sam looks through a gadget. From Enhanced SC (MIT, (c) 2026
// Joshhhuaaa; EPlayerController.uc, bShowHUD and those after it; EchelonMainHUD.uc, DrawMainHUD and s_Slavery.PostRender).
#include <algorithm>
#include <string>

#include "common/bindings.h"
#include "common/controls.h"
#include "common/enhanced.h"
#include "hud_shown.h"
#include "script.h"

using script::Get;
using script::Ref;
using script::Set;

namespace {

enhanced::Option g_all{"HUD", "show_hud", "SHOW THE HUD", true};
enhanced::Option g_life{"HUD", "show_life_bar", "SHOW THE LIFE BAR", true};
enhanced::Option g_messages{"HUD", "show_messages", "SHOW THE MESSAGES", true};
enhanced::Option g_interactions{"HUD", "show_interactions", "SHOW THE INTERACTIONS", true};
enhanced::Option g_timer{"HUD", "show_timer", "SHOW THE COUNTDOWN", true};
enhanced::Option g_items{"HUD", "show_items", "SHOW THE ITEM IN HAND", true};
enhanced::Option g_stealth{"HUD", "show_stealth_meter", "SHOW THE STEALTH METER", true};
enhanced::Option g_goal{"HUD", "show_goal", "SHOW THE CURRENT GOAL", true};
enhanced::Option g_news{"HUD", "show_mission_news", "SHOW NEW GOALS AND NOTES", true};
enhanced::Option g_crosshair{"HUD", "show_crosshair", "SHOW THE CROSSHAIR", true};
enhanced::Option g_scope{"HUD", "show_scope", "SHOW THE SCOPE", true};
enhanced::Option g_persistent{"HUD", "persistent_hud", "HUD IN GADGET VIEWS", false};

bool g_hidden = false;  // by the key SHOW / HIDE HUD, until it is pressed again or the program starts the next level
script::Tick g_key{[](const script::Moment&) {
    if (controls::TakeAction(bindings::kHud)) g_hidden = !g_hidden;
}};

}  // namespace

bool hud::Shown(Part part) {
    if (g_hidden || !g_all.On()) return false;
    switch (part) {
        case Part::All: return true;
        case Part::LifeBar: return g_life.On();
        case Part::Messages: return g_messages.On();
        case Part::Interactions: return g_interactions.On();
        case Part::Timer: return g_timer.On();
        case Part::Items: return g_items.On();
        case Part::Stealth: return g_stealth.On();
        case Part::Goal: return g_goal.On();
        case Part::News: return g_news.On();
        case Part::Crosshair: return g_crosshair.On();
        case Part::Scope: return g_scope.On();
    }
    return true;
}

namespace {

using hud::Part;
bool g_messages_drawn = false, g_stealth_drawn = false;  // in this frame

template <Part part>
void Draw(script::Frame& f) {
    if (hud::Shown(part)) f.Original();
}

script::Hook g_h1{"ETimer.PostRender", Draw<Part::Timer>};
script::Hook g_h2{"EQInvHUD.DrawRateOfFire", Draw<Part::Items>};
script::Hook g_h3{"EQInvHUD.DisplayIconsGoalNoteRecon", Draw<Part::News>};
script::Hook g_h4{"EWeaponReticle.DrawCrosshair", Draw<Part::Crosshair>};
script::Hook g_h5{"EF2000Reticle.DrawCrosshair", Draw<Part::Crosshair>};
script::Hook g_h6{"ECameraJammerView.DrawCrosshair", Draw<Part::Crosshair>};
script::Hook g_h7{"ELaserMicView.DrawCrosshair", Draw<Part::Crosshair>};
script::Hook g_h8{"EF2000Reticle.DrawDistanceMeter", Draw<Part::Scope>};
script::Hook g_h9{"EF2000Reticle.DrawQuickInv", Draw<Part::Scope>};
script::Hook g_h10{"EF2000Reticle.DrawStems", Draw<Part::Scope>};
script::Hook g_h11{"EF2000Reticle.DrawNoiseBars", Draw<Part::Scope>};
script::Hook g_h12{"EF2000Reticle.DrawGreenRing", Draw<Part::Scope>};
script::Hook g_h13{"EF2000Reticle.DrawFatigueMeter", Draw<Part::Scope>};
script::Hook g_h14{"EObjectHud.DrawSniperMask", Draw<Part::Scope>};
script::Hook g_h15{"ELaserMicView.DrawBlackMask", Draw<Part::Scope>};
script::Hook g_h16{"ELaserMicView.DrawNoiseBars", Draw<Part::Scope>};
script::Hook g_h17{"ELaserMicView.DrawSideBars", Draw<Part::Scope>};
script::Hook g_h18{"ELaserMicView.DrawTopBar", Draw<Part::Scope>};
script::Hook g_h19{"ELaserMicView.DrawBottomBar", Draw<Part::Scope>};

script::Hook g_stealth_meter{"EQInvHUD.DrawStealthMeter", [](script::Frame& f) {
    g_stealth_drawn = true;
    if (hud::Shown(Part::Stealth)) f.Original();
}};
script::Hook g_hand_item{"EQInvHUD.DrawHandItem", [](script::Frame& f) {
    if (hud::Shown(Part::Items) || f.Get<bool>("bDisplayState")) f.Original();  // the last: the quick inventory is open
}};

// The game measures its texts with the canvas the box had last, and the box that is open closes itself in its Draw
void Messages(script::Frame& f, bool open) {
    g_messages_drawn = true;
    if (hud::Shown(Part::Messages)) return f.Original();
    Set(f.self, "GCanvas", f.Get<Ref>("Canvas"));
    if (!open || script::Call(f.self, "GetCurrentNode").Get<Ref>()) return;
    Set(f.self, "bWithVoice", false);
    script::GotoState(f.self, "EndDisplay");
}
script::Hook g_m1{"ECommunicationBox.StandardDisplay.Draw", [](script::Frame& f) { Messages(f, true); }};
script::Hook g_m2{"ECommunicationBox.BeginDisplay.Draw", [](script::Frame& f) { Messages(f, false); }};
script::Hook g_m3{"ECommunicationBox.EndDisplay.Draw", [](script::Frame& f) { Messages(f, false); }};

// Hidden, the list of interactions still comes when there is something to choose
script::Hook g_interaction_box{"EchelonMainHUD.DisplayInteractIcons", [](script::Frame& f) {
    bool draw = hud::Shown(Part::Interactions);
    if (!draw) {
        const Ref pc = script::Player();
        const int count = script::Call(Get<Ref>(pc, "IManager"), "GetNbInteractions").Get<int>();
        draw = count > (Get<bool>(pc, "egi.bInteracting") ? 2 : 1) && Get<int>(pc, "EPawn.Health") > 0;
    }
    if (draw) f.Original();
}};

// ---- HUD IN GADGET VIEWS

script::Hook g_slavery{"EchelonMainHUD.s_Slavery.PostRender", [](script::Frame& f) {
    hud::life_drawn = g_messages_drawn = g_stealth_drawn = false;
    f.Original();
    const Ref hud = f.self, pc = script::Player(), canvas = f.Get<Ref>("C");
    if (!g_persistent.On() || !hud::Shown(Part::All) || !pc || !f.In("s_Slavery")) return;
    static const char* const kGadgets[] = {"s_OpticCable", "s_Zooming", "s_SplitZooming", "s_Grab", "s_RetinalScanner", "s_LaserMicTargeting",
                                           "s_UsingPalm", "s_PlayerSniping"};
    const std::string state = script::Call(pc, "GetStateName").Get<script::Name>().Text();
    if (!Get<bool>(pc, "bLockedCamera") && std::find(std::begin(kGadgets), std::end(kGadgets), state) == std::end(kGadgets)) return;
    if (!g_messages_drawn) script::Call(Get<Ref>(hud, "CommunicationBox"), "Draw", {canvas});
    if (state == "s_Grab" || state == "s_RetinalScanner") return;
    if (!hud::life_drawn) script::Call(hud, "DrawLifeBar", {canvas});
    if (!g_stealth_drawn) script::Call(Get<Ref>(hud, "QuickInvAndCurrentItems"), "DrawStealthMeter", {canvas});
}};

}  // namespace
