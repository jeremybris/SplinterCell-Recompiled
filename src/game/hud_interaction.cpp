// The list of interactions, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EchelonMainHUD.uc, DisplayInteractBox and DisplayInteractIcons;
// EGameInteraction.uc, KeyEvent): the bar behind the chosen line reaches both sides, the upper edge of the title's box is the right
// way up, and the list can run from the top down, where the game's has its first line at the bottom.
#include <cctype>
#include <string>

#include "common/enhanced.h"
#include "hud_draw.h"
#include "hud_shown.h"
#include "script.h"

using script::Get;
using script::Ref;

namespace {

enhanced::Option g_top_down{"HUD", "interactions_top_down", "INTERACTIONS FROM THE TOP", true};

constexpr int kBar = 17, kLetters = 20;

std::string Capitals(std::string s) {
    // the small letters of Latin-1 from 0xE0 on. The small font lacks capitals with accents, and the game's French does without
    constexpr char kPlain[] = "AAAAAA\xE6" "CEEEEIIII\xF0NOOOOO\xF7\xF8UUUUY\xFE\xFF";
    static_assert(sizeof(kPlain) == 33);
    for (char& c : s) {
        const uint8_t u = uint8_t(c);
        c = u >= 0xE0 ? kPlain[u - 0xE0] : u < 0x80 ? char(std::toupper(u)) : c;
    }
    return s;
}

// one line, or the title while the player chooses: then number 0 is the way out and stands in the title's box
script::Hook g_line{"EchelonMainHUD.DisplayInteractBox", [](script::Frame& f) {
    const Ref pc = script::Player(), manager = Get<Ref>(pc, "IManager");
    const int count = f.Get<int>("iNbrOfInter"), at = f.Get<int>("iCurrentInter");
    if (!manager || at < 0 || at >= script::Count(manager, "Interactions")) return;
    const Ref what = Get<Ref>(manager, "Interactions[" + std::to_string(at) + "]");
    if (!what) return;
    hud::Paint p(f.Get<Ref>("Canvas"));
    p.Font("ETextFont");
    const script::Result letter = script::Call(p.canvas, "TextSize", {"T", 0.0f, 0.0f});
    const float high = letter.Out<float>("YL");
    const int width = int(letter.Out<float>("XL") * float(kLetters)) + 6, title = int(high) + 22;
    const bool choosing = Get<bool>(pc, "egi.bInteracting"), chosen = at == Get<int>(manager, "SelectedInteractions");
    const float x = float(640 - hud::OffsetX() - kBar - width);
    float y;
    if (choosing && at == 0) y = float(hud::OffsetY() + title / 2) - high / 2;
    else {
        const int row = g_top_down.On() ? (choosing ? at - 1 : at) : count - 1 - at;
        y = float(hud::OffsetY() + title + 3) + float(row) * high;
    }
    if (chosen) {
        const bool in_title = choosing && at == 0;
        p.Color(128, 128, 128);
        p.Style(hud::kAlpha);
        p.Tile("int_selecteur", x + (in_title ? 4 : 2), y + 2, float(width - (in_title ? 8 : 4)), high - 2, 0, 0, 1, 1);
        p.Style(hud::kNormal);
        p.Color(92, 109, 76);
    } else p.Color(49, 56, 40);
    p.Text(x + 5, y, Capitals(script::Call(what, "GetDescription").Get<std::string>()));
}};

// up and down change places with the lines. 212 and 214: up and down on the pad, 38 and 40: on a keyboard
script::Hook g_keys{"EGameInteraction.s_GameInteractionMenu.KeyEvent", [](script::Frame& f) {
    if (g_top_down.On()) {
        const int key = f.Get<int>("Key");
        const int other = key == 212 ? 214 : key == 214 ? 212 : key == 38 ? 40 : key == 40 ? 38 : key;
        if (other != key) f.Set("Key", other);
    }
    f.Original();
}};

// The title's upper edge
#define EDGE "p:ETGAME.qi_bord_h2 39 3F 93 00 p:EchelonMainHUD.DisplayInteractIcons.INTER_BOX_WIDTH 2C 10 16 1E f:4 1E f:0 "
script::Patch g_edge{"EchelonMainHUD.DisplayInteractIcons", EDGE "1E f:0 1E f:1 1E f:4", EDGE "1E f:4 1E f:1 1E f:-4"};

// The box moves with the life bar
script::Hook g_box{"EchelonMainHUD.DisplayInteractIcons", [](script::Frame& f) {
    const hud::BelowLifeBar below(hud::LifeBarLies());
    f.Original();
}};

}  // namespace
