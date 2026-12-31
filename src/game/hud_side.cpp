// In widescreen the HUD stands in the corners of the whole picture. The game places it for 4:3, so each part goes with the edge
// that its place is reckoned from: messages and countdown with the left one, everything else with the right one. Crosshairs,
// scopes, the views of cameras and all menus stay in the middle. The life bar and the number of alarms are drawn by the program,
// and placed, in hud_lifebar.cpp and hud_goal.cpp.
#include "hud_side.h"

#include "script.h"

namespace {

using hud::Side;

template <Side side, int>
void Draw(script::Frame& f) {
    const hud::At at(side);
    f.Original();
}
template <int n> constexpr auto Left = Draw<Side::Left, n>;
template <int n> constexpr auto Right = Draw<Side::Right, n>;

script::Hook g_l1{"ECommunicationBox.StandardDisplay.Draw", Left<1>};
script::Hook g_l2{"ECommunicationBox.BeginDisplay.Draw", Left<2>};
script::Hook g_l3{"ECommunicationBox.EndDisplay.Draw", Left<3>};
script::Hook g_l4{"ECommunicationBox.DrawConfig", Left<4>};
script::Hook g_l5{"ETimer.PostRender", Left<5>};

script::Hook g_r1{"EchelonMainHUD.DisplayInteractIcons", Right<1>};
script::Hook g_r2{"EQInvHUD.PostRender", Right<2>};
script::Hook g_r3{"EQInvHUD.s_QDisplay.PostRender", Right<3>};
script::Hook g_r4{"EQInvHUD.DrawStealthMeter", Right<4>};    // called alone too: hud_show.cpp
script::Hook g_r9{"EQInvHUD.DisplayCurrentGoal", Right<9>};  // hud_goal.cpp
// the boxes beside the life bar
script::Hook g_r5{"ECameraJammerView.DrawView", Right<5>};
script::Hook g_r6{"ERetinalScanner.DrawStaticFrame", Right<6>};
script::Hook g_r7{"ERetinalScanner.DrawDynamicStuff", Right<7>};
script::Hook g_r8{"ETurretController.DrawView", Right<8>};
script::Hook g_m1{"ECameraJammerView.DrawCrosshair", Draw<Side::Middle, 1>};

}  // namespace
