// The box with the current goal at the bottom of the screen, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EQInvHUD.uc, Tick,
// PostRender, DrawAlarmBox; EKeyPadInteraction.uc, Touch; EPlayerController.uc, bShowKeypadGoal and the others):
// - it slides with the time that passed, where the game drops all of a step below a hundredth of a second, and it slides in the
//   first time as well;
// - it says the code of the keypad Sam stands at, if he has read it in one of his notes;
// - it names the item taken in hand, for 3 seconds;
// - beside it, or in the other corner of a widescreen picture, the number of alarms.
#include <algorithm>
#include <string>

#include "common/language.h"
#include "common/enhanced.h"
#include "hud_draw.h"
#include "hud_shown.h"
#include "hud_side.h"
#include "script.h"

using script::Get;
using script::Ref;
using script::Set;

namespace {

enhanced::Option g_keypad{"HUD", "show_keypad_code", "KEYPAD CODE SAM HAS READ", true};
enhanced::Option g_gadget{"HUD", "show_current_gadget", "NAME OF THE ITEM IN HAND", false};
enhanced::Option g_alarms{"HUD", "show_alarms", "NUMBER OF ALARMS", true};

constexpr float kGadgetSeconds = 3, kFlashSeconds = 0.25f;
constexpr int kFlashes = 24, kBoxWidth = 475, kHidden = 100;

float g_slide = 0;         // what of a point the slide still owes
bool g_first = true;       // no goal was shown yet
bool g_showing = false;    // the box was drawn in this frame
Ref g_pad = 0;             // the last EKeyPadInteraction Sam stood at
Ref g_item = 0;            // in hand
std::string g_item_name;
float g_item_seconds = 0;  // left
bool g_item_known = false;
int g_stage = -1;          // of the alarms, -1 before it is known
script::Store<bool> g_one_alarm{"hud_one_alarm", script::kSaved};  // [0]: this part of the level ends with the first alarm
float g_flash = -1;        // seconds since the last alarm, below 0 for long ago

script::OnLevel g_level{[](bool from_save) {
    g_first = !from_save;
    g_slide = 0;
    g_pad = g_item = 0;
    g_item_known = false;
    g_item_seconds = 0;
    g_flash = -1;
    g_stage = -1;
}};

script::Hook g_tick{"EQInvHUD.Tick", [](script::Frame& f) {
    const Ref hud = f.self;
    const float step = f.Get<float>("Delta");
    const int before = Get<int>(hud, "iCurrentPos");
    f.Original();
    // the same, but with the parts below 1 kept for the next time
    const bool away = Get<bool>(hud, "bStopDrawing");
    if (!away || before < kHidden) {
        g_slide += step * 100;
        const int whole = int(g_slide);
        g_slide -= float(whole);
        Set(hud, "iCurrentPos", hud::Clamp(away ? before + whole : before - whole, 0, kHidden));
    }
    if (g_item_seconds > 0) g_item_seconds -= step;
    if (g_flash >= 0 && (g_flash += step) > kFlashes * kFlashSeconds) g_flash = -1;
}};

// ---- The keypad

std::string Code() {  // of the keypad Sam stands at, "" unless he read it
    const Ref pc = script::Player();
    if (!g_keypad.On() || !g_pad || !pc) return "";
    // the first while he stands there, the second while he presses its keys
    if (Get<Ref>(g_pad, "InteractionPlayerController") != pc && Get<Ref>(g_pad, "InteractionController") != pc) return "";
    const Ref keypad = Get<Ref>(g_pad, "MyKeyPad");
    const std::string code = Get<std::string>(keypad, "AccessCode");
    if (code.empty() || Get<bool>(keypad, "bDeleteMe")) return "";
    if (script::Call(keypad, "IsInState", {script::Name("s_AccessGranted")}).Get<bool>()) {
        g_pad = 0;  // the door is open
        return "";
    }
    Ref node = Get<Ref>(pc, "NoteBook.FirstNode");
    for (int i = 0; node && i < 500; ++i, node = Get<Ref>(node, "NextNode"))
        if (Get<std::string>(Get<Ref>(node, "Data"), "Note").find(code) != std::string::npos) return code;
    return "";
}

script::Hook g_touch{"EInteractObject.Touch", [](script::Frame& f) {
    f.Original();
    if (script::Player() && Get<Ref>(f.self, "InteractionPlayerController") == script::Player() && script::PathOf(script::ClassOf(f.self)) == "EKeyPadInteraction")
        g_pad = f.self;
}};

// ---- The alarms

void DrawAlarms(Ref canvas, int slide) {
    if (g_stage < 0 || Get<bool>(script::Level(), "bIgnoreAlarmStage")) return;
    hud::Paint p(canvas);
    p.Font("ETextFont");
    constexpr int kMost = 4;  // the last one ends the game
    const bool one = g_one_alarm[0];
    const int most = one ? 1 : kMost, count = one ? std::max(g_stage - (kMost - 1), 0) : std::min(g_stage, most);
    const int height = int(p.LineHeight() + 10), width = 50;
    const bool corner = ScWideFrame();  // the left one of a widescreen picture, clear of the goal
    const hud::At at(corner ? hud::Side::Left : hud::Side::Right);
    int x = corner ? hud::OffsetX() : 640 - hud::OffsetX() - 96 - kBoxWidth - 5;
    // the countdown, above it, comes down to it with a HUD that the player moved further in
    if (const Ref timer = corner && hud::OffsetY() > 39 ? Get<Ref>(script::Player(), "myHUD.TimerView") : 0) x += 16 + Get<int>(timer, "boxWidth") + 5;
    const int y = 480 - hud::OffsetY() + 1 - 25 - 4;
    const int alpha = g_showing && !corner ? hud::Clamp(slide * 255 / kHidden, 0, 255) : 255;  // in 4:3 it stands where the goal comes
    if (alpha <= 0) return;
    const float tile = float(alpha);
    p.Style(hud::kAlpha);
    p.Color(128, 128, 128, int(tile));
    const float l = float(x), t = float(y), r = float(x + width), b = float(y + height);
    p.Tile("int_coin", l, t, 3, 3, 0, 3, 3, -3);
    p.Tile("int_coin", l, b - 3, 3, 3, 0, 0, 3, 3);
    p.Tile("int_coin", r - 3, t, 3, 3, 3, 3, -3, -3);
    p.Tile("int_coin", r - 3, b - 3, 3, 3, 3, 0, -3, 3);
    p.Tile("int_bord_v", l, t + 3, 2, float(height - 6), 0, 0, 2, 1);
    p.Tile("int_bord_v", r - 2, t + 3, 2, float(height - 6), 2, 1, -2, -1);
    p.Tile("int_bord_h", l + 3, t, float(width - 6), 2, 0, 0, 1, 2);
    p.Tile("int_bord_h", l + 3, b - 2, float(width - 6), 2, 0, 0, 1, 2);
    p.Fill(l + 2, t + 2, float(width - 4), float(height - 4), 0, 0, 0, 200 * alpha / 255);
    if (g_flash < 0 || int(g_flash / kFlashSeconds) % 2) {
        const bool red = g_flash >= 0;
        // the bell: no picture of it is on the disc
        const int cr = red ? 128 : 68, cg = red ? 20 : 77, cb = red ? 20 : 55;
        const float bx = l + 6, by = t + float(height - 9) / 2;
        p.Fill(bx + 3, by, 2, 1, cr, cg, cb, alpha);
        p.Fill(bx + 2, by + 1, 4, 2, cr, cg, cb, alpha);
        p.Fill(bx + 1, by + 3, 6, 3, cr, cg, cb, alpha);
        p.Fill(bx, by + 6, 8, 1, cr, cg, cb, alpha);
        p.Fill(bx + 3, by + 8, 2, 1, cr, cg, cb, alpha);
        p.Style(hud::kAlpha);
        p.Color(cr, cg, cb, alpha);
        p.Text(l + 17, t + 4, std::to_string(count) + "/" + std::to_string(most));
        p.Style(hud::kNormal);
    }
    p.Color(128, 128, 128);
}

// ---- All of it

script::Hook g_goal{"EQInvHUD.DisplayCurrentGoal", [](script::Frame& f) {
    if (!hud::Shown(hud::Part::Goal)) return;
    if (g_first) {
        g_first = false;
        Set(f.self, "iCurrentPos", kHidden);
    }
    g_showing = true;
    f.Original();
}};

script::Hook g_draw{"EQInvHUD.PostRender", [](script::Frame& f) {
    const Ref hud = f.self, pc = script::Player();
    g_showing = false;
    const Ref item = script::Call(Get<Ref>(hud, "PCInventory"), "GetSelectedItem").Get<Ref>();
    if (item != g_item || !g_item_known) {
        if (g_item_known && item && g_gadget.On()) {
            g_item_name = script::Call(hud, "Localize", {"InventoryItem", Get<std::string>(item, "ItemName"), "Localization\\HUD"}).Get<std::string>();
            g_item_seconds = kGadgetSeconds;
        } else g_item_seconds = 0;
        g_item = item;
        g_item_known = true;
    }

    const std::string code = Code();
    const bool special = !code.empty() || (g_gadget.On() && g_item_seconds > 0 && !g_item_name.empty());
    if (!special || !pc) f.Original();
    else {
        // the game asks for the goal in three parts and shows none while they are empty
        const std::string key = Get<std::string>(pc, "CurrentGoalKey");
        Set(pc, "CurrentGoalKey", "");
        f.Original();
        Set(pc, "CurrentGoalKey", key);
        Set(hud, "sCurrentGoal", !code.empty() ? language::Text("This door's keypad code is: ") + code : g_item_name);
        // it stays while Sam moves
        const script::Vector speed = Get<script::Vector>(pc, "EPawn.Velocity");
        Set(pc, "EPawn.Velocity", script::Vector{});
        Set(hud, "bStopDrawing", false);
        Set(hud, "bStartTimer", false);
        script::Call(hud, "DisplayCurrentGoal", {f.Get<Ref>("C")});
        Set(pc, "EPawn.Velocity", speed);
    }
    if (g_alarms.On() && hud::Shown(hud::Part::All)) DrawAlarms(f.Get<Ref>("C"), Get<int>(hud, "iCurrentPos"));
}};

script::Tick g_watch{[](const script::Moment&) {
    const Ref level = script::Level();
    if (!script::Has(level, "AlarmStage")) return;
    const int stage = Get<int>(level, "AlarmStage");
    if (g_stage >= 0 && stage > g_stage) g_flash = 0;
    g_stage = stage;
}};
// where one alarm is too many the scripts of the level set the count to 3
script::Hook g_set_stage{"EPattern.SetAlarmStage", [](script::Frame& f) {
    f.Original();
    g_one_alarm[0] = f.Get<int>("iNewStage") == 3;
    g_stage = -1;
}};

}  // namespace
