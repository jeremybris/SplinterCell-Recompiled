// Which parts of the HUD the player wants to see: hud_show.cpp
#pragma once

namespace hud {

enum class Part { All, LifeBar, Messages, Interactions, Timer, Items, Stealth, Goal, News, Crosshair, Scope };
bool Shown(Part part);     // with SHOW THE HUD off, none
bool LifeBarLies();        // hud_lifebar.cpp
inline bool life_drawn = false;  // in this frame

}  // namespace hud
