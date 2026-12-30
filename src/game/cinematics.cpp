// LETTERBOX IN CINEMATICS, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EchelonMainHUD.uc, s_Cinematic.PostRender): without it the
// game's own scenes have the whole screen.
#include "common/enhanced.h"
#include "script.h"

namespace {

enhanced::Option g_letterbox{"HUD", "letterbox_cinematics", "LETTERBOX IN CINEMATICS", true};

script::Native g_wanted{"Letterbox", [](script::Frame& f) { f.Return(g_letterbox.On()); }};

// The function first draws the bars, by Canvas.DrawLine at 10 and at 46, and goes on at 84. The first one moves behind the end of the
// code to make room for "if (Letterbox)".
#define CANVAS "p:EchelonMainHUD.s_Cinematic.PostRender.Canvas"
#define LEVEL "p:EchelonMainHUD.ELevel"
#define TOP_BAR                                                                                                             \
    "19 00 " CANVAS " @2D 00 65 18 25 25 1D i:640 2C 3C 19 00 " CANVAS " @5 04 01 p:ECanvas.Black 1D i:-1 19 01 " LEVEL \
    " @5 04 01 p:EchelonLevelInfo.TMENU 16"
script::Patch g_bars{"EchelonMainHUD.s_Cinematic.PostRender", TOP_BAR, "07 @84 cpp:Letterbox 06 @append", TOP_BAR " 06 @next"};

}  // namespace
