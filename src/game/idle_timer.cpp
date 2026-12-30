// The videos the main menu shows when nobody plays can be left out, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa;
// src/fixes/idle_timers.cpp, bDisableMenuIdleTimer). 0x161F26 counts the seconds and starts one after 100.
#include "common/enhanced.h"
#include "script.h"

namespace {

enhanced::Option g_videos{"MENUS", "menu_idle_videos", "VIDEOS IN THE IDLE MENU", true};

script::Hook g_tick{"EMainMenuHUD.Tick", [](script::Frame& f) {
    if (!g_videos.On()) script::Set(f.self, "DemoTimer", 0.0f);
    f.Original();
}};

}  // namespace
