// The life bar, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EchelonMainHUD.uc, DrawLifeBar and DrawLifeBarHorizontal): the gap at its
// top is closed, and on demand it lies. The mod's pictures for the one that lies are not on the disc: the corners are the game's
// others and its sides are plain lines.
#include <algorithm>

#include "common/enhanced.h"
#include "hud_draw.h"
#include "hud_shown.h"
#include "hud_side.h"
#include "script.h"

using script::Get;
using script::Ref;
using script::Set;

namespace {

enhanced::Option g_lying{"HUD", "horizontal_life_bar", "HORIZONTAL LIFE BAR", false};

constexpr int kWide = 17, kLong = 194;

float Health() {
    const Ref pc = script::Player();
    if (!Get<Ref>(pc, "Pawn")) return 0;
    const int most = Get<int>(pc, "EPawn.InitialHealth");
    return most > 0 ? std::max(float(Get<int>(pc, "EPawn.Health")) / float(most), 0.0f) : 0;
}

void Standing(hud::Paint& p) {
    const float x = float(640 - hud::OffsetX() - kWide), y = float(hud::OffsetY()), health = Health();
    p.Color(128, 128, 128);
    p.Style(hud::kAlpha);
    p.Tile("qi_coin2", x, y, 8, 4, 8, 4, -8, -4);
    p.Tile("qi_coin1", x, y + kLong - 7, 8, 7, 0, 0, 8, 7);
    p.Tile("qi_coin2", x + kWide - 8, y, 8, 4, 0, 4, 8, -4);
    p.Tile("qi_coin1", x + kWide - 8, y + kLong - 7, 8, 7, 8, 0, -8, 7);
    p.Tile("qi_bord_v", x, y + 4, 5, kLong - 11, 0, 0, 5, 1);
    p.Tile("qi_bord_v", x + kWide - 5, y + 4, 5, kLong - 11, 5, 0, -5, 1);
    p.Tile("qi_bord_h2", x + 8, y, kWide - 16, 4, 0, 4, 1, -4);  // the game drew it upside down
    p.Tile("qi_bord_h", x + 8, y + kLong - 6, kWide - 16, 6, 0, 0, 1, 6);
    p.Color(0, 0, 0, 40);
    p.Tile("lf_niv_plein", x + 5, y + 4, 8, kLong - 10, 0, 0, 7, 1);
    p.Style(hud::kNormal);
    if (health <= 0) return;
    const float size = float(int(float(kLong - 8) * health));  // the game: 10, and 7 from the bottom
    p.Color(128, 128 + int(127 * (1 - std::min(health, 1.0f))), 128);
    p.Tile("lf_niv_plein", x + 4, y + kLong - size - 5, 8, size, 0, 0, 7, 1);
}

void Lying(hud::Paint& p) {
    p.Font("ETextFont");
    const int width = int(script::Call(p.canvas, "TextSize", {"T", 0.0f, 0.0f}).Out<float>("XL") * 20) + 6;  // that of the box below
    const float x = float(640 - hud::OffsetX() - width), y = float(hud::OffsetY()), w = float(width), health = Health();
    p.Fill(x + 4, y + 4, w - 8, kWide - 8, 0, 0, 0, 120);
    p.Color(128, 128, 128);
    p.Style(hud::kAlpha);
    p.Tile("qi_coin2", x, y, 8, 4, 8, 4, -8, -4);
    p.Tile("qi_coin2", x + w - 8, y, 8, 4, 0, 4, 8, -4);
    p.Tile("qi_coin2", x, y + kWide - 4, 8, 4, 8, 0, -8, 4);
    p.Tile("qi_coin2", x + w - 8, y + kWide - 4, 8, 4, 0, 0, 8, 4);
    p.Tile("qi_bord_h2", x + 8, y, w - 16, 4, 0, 4, 1, -4);
    p.Tile("qi_bord_h2", x + 8, y + kWide - 4, w - 16, 4, 0, 0, 1, 4);
    p.Tile("qi_bord_v", x, y + 4, 5, kWide - 8, 0, 0, 5, 1);
    p.Tile("qi_bord_v", x + w - 5, y + 4, 5, kWide - 8, 5, 0, -5, 1);
    p.Style(hud::kNormal);
    if (health <= 0) return;
    // the colour of the one that stands, a column of its picture at a time
    p.Color(128, 128 + int(127 * (1 - std::min(health, 1.0f))), 128);
    const float size = float(int((w - 10) * std::min(health, 1.0f)));
    p.Tile("lf_niv_plein", x + 5, y + 5, size, kWide - 9, 3, 0, 1, 1);
}

script::Hook g_bar{"EchelonMainHUD.DrawLifeBar", [](script::Frame& f) {
    hud::Paint p(f.Get<Ref>("Canvas"));
    hud::life_drawn = true;
    if (!hud::Shown(hud::Part::LifeBar)) return;
    const hud::At at(hud::Side::Right);
    g_lying.On() ? Lying(p) : Standing(p);
}};

// What stands beside it. The interaction box: hud_interaction.cpp
template <int>
void Below(script::Frame& f) {
    const hud::BelowLifeBar below(g_lying.On());
    f.Original();
}
script::Hook g_jammer{"ECameraJammerView.DrawView", Below<0>};
script::Hook g_retinal1{"ERetinalScanner.DrawStaticFrame", Below<0>};
script::Hook g_retinal2{"ERetinalScanner.DrawDynamicStuff", Below<0>};
script::Hook g_turret{"ETurretController.DrawView", Below<0>};

}  // namespace

bool hud::LifeBarLies() { return g_lying.On(); }
