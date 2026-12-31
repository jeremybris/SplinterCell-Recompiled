// Drawing on the game's canvas, 640x480, the way its HUD scripts do: tiles of the texture managers by their names, plain
// surfaces and text. Inside a Hook of a PostRender or a Draw function only.
#pragma once
#include <string>

#include "script.h"

namespace hud {

constexpr int kNormal = 1, kAlpha = 5;  // Canvas.Style
constexpr int kLeft = 0, kRight = 1, kCentre = 2;

struct Paint {
    script::Ref canvas, level, tiles;  // tiles: ELevel.TGAME

    explicit Paint(script::Ref c) : canvas(c), level(script::Level()), tiles(script::Get<script::Ref>(level, "TGAME")) {}

    void At(float x, float y) { script::Call(canvas, "SetPos", {x, y}); }
    void Color(int r, int g, int b, int a = 255) { script::Call(canvas, "SetDrawColor", {r, g, b, a}); }
    void Style(int style) { script::Set(canvas, "Style", style); }
    void Font(const char* name) { script::Set(canvas, "Font", script::Get<script::Ref>(canvas, name)); }
    // u and v are where in the tile, uw and vh how much of it, below 0 for turned over
    void Tile(const char* tile, float x, float y, float w, float h, float u, float v, float uw, float vh) {
        At(x, y);
        script::Call(tiles, "DrawTileFromManager", {canvas, script::Get<int>(tiles, tile), w, h, u, v, uw, vh});
    }
    void Fill(float x, float y, float w, float h, int r, int g, int b, int a) {
        Style(kAlpha);
        Color(r, g, b, a);
        Tile("pixel", x, y, w, h, 0, 0, 1, 1);
        Style(kNormal);
    }
    void Text(float x, float y, const std::string& text, int align = kLeft) {
        At(x, y);
        script::Call(canvas, "DrawTextAligned", {text, align});
    }
    float LineHeight() { return script::Call(canvas, "TextSize", {"T", 0.0f, 0.0f}).Out<float>("YL"); }
};

inline int OffsetX() { return script::Get<int>(script::Level(), "Game.HUD_OFFSET_X"); }
inline int OffsetY() { return script::Get<int>(script::Level(), "Game.HUD_OFFSET_Y"); }
inline int Clamp(int v, int from, int to) { return v < from ? from : v > to ? to : v; }

// What stands at the left of the life bar goes below it when that lies: the scripts reckon both places from the edges of the HUD
class BelowLifeBar {
public:
    explicit BelowLifeBar(bool on) : on_(on), x_(OffsetX()), y_(OffsetY()) { if (on_) Move(x_ - kBar, y_ + kBar); }
    ~BelowLifeBar() { if (on_) Move(x_, y_); }
    BelowLifeBar(const BelowLifeBar&) = delete;
    BelowLifeBar& operator=(const BelowLifeBar&) = delete;

private:
    static constexpr int kBar = 17;
    static void Move(int x, int y) {
        script::Set(script::Level(), "Game.HUD_OFFSET_X", x);
        script::Set(script::Level(), "Game.HUD_OFFSET_Y", y);
    }
    const bool on_;
    const int x_, y_;
};

}  // namespace hud
