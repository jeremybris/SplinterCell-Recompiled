// The sides of a widescreen picture for the HUD: hud_side.cpp
#pragma once

bool ScWideFrame();  // hooks.cpp: the picture is a widescreen one of a level, wider than the 4:3 the game draws its canvas for

namespace hud {

// What the tiles of the canvas are kept beside, where they get their shape back in a widescreen picture: hooks.cpp, DrawTile
enum class Side { Middle, Left, Right };
inline Side side = Side::Middle;  // game thread

class At {
public:
    explicit At(Side s) : before_(side) { side = s; }
    ~At() { side = before_; }
    At(const At&) = delete;
    At& operator=(const At&) = delete;

private:
    const Side before_;
};

}  // namespace hud
