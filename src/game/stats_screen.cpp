// The page of the mission's statistics, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa): EPlayerStatsHUD.uc DrawPlayerStats, and
// EGameMenuHUD.uc for its place at the end of a mission. Counted in mission_stats.cpp.
//
// At the end of a mission it comes over the page MISSION COMPLETE once that has been read, and that page waits: its time is held
// just before it would go away. A goes on from both. In a mission BACK opens it on the pause menu, where BACK has nothing to do
// that B does not; the achievements are the pages after it. The game draws the text and the box.
#include <algorithm>
#include <cstdio>
#include <string>

#include "achievements.h"
#include "common/controls.h"
#include "cursor.h"
#include "core/host_file.h"
#include "menu.h"
#include "mission_stats.h"
#include "profile_file.h"
#include "profile_mode.h"
#include "script.h"

using namespace kernel;
using namespace menu_ui;
using script::Get;
using script::Ref;

namespace {

constexpr uint32_t kStyle = 0x70;                    // of the canvas, a byte: 1 plain, 5 with alpha
constexpr uint32_t kTextures = 0x2A0;                // of a menu: the texture manager
constexpr uint32_t kSeconds = 0x454;                 // of the page at the end of a mission
constexpr float kRead = 3.0f, kHeld = 4.9f;          // it slides away from 5 on

bool g_open = false;      // on the pause menu
bool g_ending = false;    // at the end of a mission
bool g_seen = false;      // and that is over
bool g_last = false;      // the last level, whose end is held back
bool g_pressed = false;   // the press that closes it came while it was there

struct Colour {
    uint32_t r, g, b;
};
constexpr Colour kTitle{150, 158, 124}, kText{180, 180, 180}, kSection{110, 122, 88}, kBad{255, 50, 50};

// the canvas draws text twice as bright as its colour says
void SetColour(X86Context& ctx, uint32_t canvas, Colour c) { Virtual(ctx, canvas, kSetColor, {c.r / 2, c.g / 2, c.b / 2, 0xFF}); }

void Fill(X86Context& ctx, uint32_t menu, uint32_t canvas, int x, int y, int w, int h, uint32_t alpha) {
    static const uint32_t black = [] {
        const uint32_t at = mem::AllocSystem(4);
        W32(at, 0xFF000000);
        return at;
    }();
    const uint32_t style = R32(canvas + kStyle);
    W32(canvas + kStyle, (style & ~0xFFu) | 5);
    This(ctx, 0x14D890, canvas, {uint32_t(x), uint32_t(y), uint32_t(w), uint32_t(h), black, alpha, R32(menu + kTextures)});
    W32(canvas + kStyle, style);
}

const char* Button(const char* pad, const char* key) { return controls::KeyboardLast() ? key : pad; }

std::string Time(int seconds) {
    char s[32];
    std::snprintf(s, sizeof(s), "%02d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
    return s;
}

std::string Difficulty() {
    const Ref player = script::Player();
    const bool hard = player && Get<int>(player, "playerInfo.Difficulty") > 0;
    const std::string s = language::Text(profile_mode::Elite() ? "Elite" : hard ? "Hard" : "Normal");
    return profile_mode::Permadeath() ? s + language::Text(" (Permadeath)") : s;
}

constexpr int kX = 70, kY = 15, kW = 500, kH = 450, kBar = 26;
constexpr int kWide = 580;  // for the achievements

void Achievements(X86Context& ctx, uint32_t menu, uint32_t canvas, int page) {
    const uint32_t font = R32(canvas + kFont), colour = R32(canvas + kColor);
    if (const Ref small = Get<Ref>(canvas, "ETextFont")) W32(canvas + kFont, small);
    achievements::Box(ctx, menu, canvas, 320 - kWide / 2, kY, kWide, kH);
    auto middle = [&](int y, const std::string& s, Colour with) {
        const int w = TextWidth(ctx, canvas, GuestText(s));
        SetColour(ctx, canvas, with);
        Draw(ctx, canvas, kX + (kW - w) / 2, y, GuestText(s));
    };
    middle(kY + 10, achievements::Title(language::Text("ACHIEVEMENTS ") + std::to_string(page + 1) + "/" + std::to_string(achievements::Pages())), kTitle);
    achievements::DrawPage(ctx, canvas, 320 - kWide / 2 + 16, kY + kBar + 4, kWide - 32, page);
    middle(kY + kH - 10 - TextHeight(ctx, canvas), language::Text("LEFT / RIGHT: Page    ") + Button("B", "ESC") + language::Text(": Back"), kText);
    W32(canvas + kFont, font);
    W32(canvas + kColor, colour);
}

void Page(X86Context& ctx, uint32_t menu, uint32_t canvas, const std::string& hint) {
    const stats::Record& r = stats::Now();
    const auto& c = r.count;
    const bool ghost = stats::mode.Value() == 1;
    const uint32_t font = R32(canvas + kFont), colour = R32(canvas + kColor);
    if (const Ref small = Get<Ref>(canvas, "ETextFont")) W32(canvas + kFont, small);

    achievements::Box(ctx, menu, canvas, kX, kY, kW, kH);
    const int height = TextHeight(ctx, canvas), pitch = std::min(height + 1, 15);

    auto Middle = [&](int y, const std::string& s, Colour with) {
        const uint32_t text = GuestText(s);
        const int w = TextWidth(ctx, canvas, text);
        SetColour(ctx, canvas, with);
        Draw(ctx, canvas, kX + (kW - w) / 2, y, GuestText(s));
    };
    Middle(kY + 10, achievements::Title(language::Text("MISSION STATISTICS")), kTitle);
    int y = kY + kBar + 3;
    auto Section = [&](const char* name) {
        y += 2;
        SetColour(ctx, canvas, kSection);
        Draw(ctx, canvas, kX + 14, y, GuestText(name));
        y += pitch;
    };
    auto Line = [&](const char* name, const std::string& value) {
        SetColour(ctx, canvas, kText);
        Draw(ctx, canvas, kX + 26, y, GuestText(name));
        Draw(ctx, canvas, std::min(kX + kW * 64 / 100, kX + kW - 14 - TextWidth(ctx, canvas, GuestText(value))), y, GuestText(value));
        y += pitch;
    };
    auto Count = [&](const char* name, int value) { Line(name, std::to_string(value)); };

    const int mission = stats::Mission(script::MapName());
    Section("Mission Information");
    Line("Mission:", mission < 0 ? script::MapName() : stats::MissionName(mission));
    Line("Time:", Time(int(r.seconds)));
    Line("Difficulty:", Difficulty());
    Section("Alarm Statistics");
    Count("Times Identified as Intruder:", c[stats::kIdentified]);
    Count("Bodies Found:", c[stats::kBodyFound]);
    Count("Alarms Triggered:", c[stats::kAlarm]);
    Section("Enemy Statistics");
    Count("Enemies Knocked Out:", c[stats::kEnemyKO] + c[stats::kEnemyKORequired]);
    Count("Enemies Injured:", c[stats::kEnemyInjured]);
    Count("Enemies Killed:", c[stats::kEnemyKilled] + c[stats::kEnemyKilledRequired]);
    Section("Civilian Statistics");
    Count("Civilians Knocked Out:", c[stats::kCivilianKO] + c[stats::kCivilianKORequired]);
    Count("Civilians Injured:", c[stats::kCivilianInjured]);
    Count("Civilians Killed:", c[stats::kCivilianKilled] + c[stats::kCivilianKilledRequired]);
    Section("Miscellaneous Statistics");
    Count("Bullets Fired:", c[stats::kBullets]);
    Count("Lights Destroyed:", c[stats::kLights]);
    Count("Objects Destroyed:", c[stats::kObjects]);
    Count("Locks Picked:", c[stats::kLocksPicked]);
    Count("Locks Destroyed:", c[stats::kLocksDestroyed]);
    Count("Medkits Used:", c[stats::kMedkits]);
    y += 4;
    const std::string rating = std::to_string(ghost ? stats::Ghost(r) : stats::Stealth(r)) + "%";
    Middle(y, language::Text(ghost ? "GHOST RATING: " : "STEALTH RATING: ") + rating, kTitle);
    y += pitch;
    const std::string n = "." + std::to_string(mission);
    if (r.cheated) {
        Middle(y, "CHEATS ACTIVE", kBad);
    } else if (r.skipped) {
        Middle(y, "Not recorded: not begun at the first part", kSection);
    } else if (const std::string best = profile_file::Get((ghost ? "ghost" : "stealth") + n); !best.empty()) {
        const int time = profile_file::Number("time" + n);
        Middle(y, language::Text("Best: ") + best + "%" + (time ? "   " + Time(time) : ""), kSection);
    }
    y += pitch;
    Middle(kY + kH - 10 - height, hint, kText);
    W32(canvas + kFont, font);
    W32(canvas + kColor, colour);
}

bool Is(const std::string& key, std::initializer_list<const char*> names) {
    for (const char* n : names)
        if (!_stricmp(key.c_str(), n)) return true;
    return false;
}

// ---- The end of a mission

void Leave(uint32_t menu) {
    g_ending = false;
    g_seen = true;
    Sound(script::Context(), menu, kSelectSound, 3);
    if (!g_last) return;
    g_last = false;
    script::CallFunction(menu, script::Find("EGameMenuHUD.s_MissionComplete.BeginState"));  // on to the last film
}

script::Hook g_begin{"EGameMenuHUD.s_MissionComplete.BeginState", [](script::Frame& f) {
    const bool shown = stats::mode.On() && stats::Now().complete && !g_seen;
    const std::string map = script::MapName();
    g_last = shown && stats::Mission(map) == stats::kMissions - 1 && stats::LastPart(map);  // that one's page leaves at once
    g_ending = g_last;
    if (!g_last) f.Original();
}};
script::Hook g_tick{"EGameMenuHUD.s_MissionComplete.Tick", [](script::Frame& f) {
    if (g_last) return;
    f.Original();
    if (g_seen || !stats::mode.On() || !stats::Now().complete) {
        g_ending = false;
        return;
    }
    if (GF(f.self + kSeconds) >= kRead) g_ending = true;
    if (g_ending && GF(f.self + kSeconds) > kHeld) W32(f.self + kSeconds, Bits(kHeld));
}};
script::Hook g_draw{"EGameMenuHUD.s_MissionComplete.PostRender", [](script::Frame& f) {
    X86Context& ctx = script::Context();
    const uint32_t canvas = f.Get<Ref>("Canvas");
    if (g_last) Fill(ctx, f.self, canvas, 0, 0, 640, 480, 255);
    else f.Original();
    if (!g_ending || !canvas) return;
    Page(ctx, f.self, canvas, std::string(Button("A", "ENTER")) + language::Text(": Continue"));
}};
script::Hook g_keys{"EGameMenuHUD.s_MissionComplete.KeyEvent", [](script::Frame& f) {
    if (!g_ending) return f.Original();
    const std::string key = f.Get<std::string>("Key");
    const int action = f.Get<int>("Action");
    if (Is(key, {"Interaction", "FullInventory"})) {
        if (action == int(kPress)) g_pressed = true;
        if (action == int(kRelease) && g_pressed) {
            g_pressed = false;
            const bool last = g_last;
            Leave(f.self);
            if (!last) return f.Original();  // it goes on at this key, as without the statistics
        }
    }
    f.Return(true);
}};

// ---- The pause menu

int g_page = 0;
std::string Hint() { return std::string(Button("BACK", "F1")) + language::Text(stats::mode.On() ? ": Statistics" : ": Achievements"); }
int Pages() { return (stats::mode.On() ? 1 : 0) + (achievements::On() ? achievements::Pages() : 0); }  // the statistics come first

uint32_t MenuOf(uint32_t hud) { return Get<Ref>(hud, "GameMenuHUD"); }
bool Free(uint32_t menu) { return !(R32(menu + 0x3AC) & 1) && !(R32(menu + 0x37C) & 1); }  // no page or box of its own over it

script::Hook g_pause_begin{"EchelonMainHUD.s_GameMenu.BeginState", [](script::Frame& f) {
    g_open = g_pressed = false;
    f.Original();
}};
script::Hook g_pause_end{"EchelonMainHUD.s_GameMenu.EndState", [](script::Frame& f) {
    g_open = false;
    f.Original();
}};
script::Hook g_pause_start{"EchelonMainHUD.s_GameMenu.FullInventory", [](script::Frame& f) {  // START leaves the menu
    if (!g_open) f.Original();
}};
script::Hook g_pause_draw{"EchelonMainHUD.s_GameMenu.PostRender", [](script::Frame& f) {
    f.Original();
    X86Context& ctx = script::Context();
    const uint32_t menu = MenuOf(f.self), canvas = f.Get<Ref>("C");
    if (!menu || !canvas || !Pages()) return;
    if (g_open) {
        g_page = std::min(g_page, Pages() - 1);
        const int first = stats::mode.On() ? 1 : 0;
        // a click at the left or right turns the page, one on the line below them closes it
        if (Pages() > 1) cursor::Box({{0, 0, 320, 440, {}, {{kLeft}}}, {320, 0, 320, 440, {}, {{kRight}}}, {0, 440, 640, 40, {}, {{kB}}}});
        else cursor::Box({{0, 0, 640, 480, {}, {{kB}}}});
        if (g_page < first) return Page(ctx, menu, canvas, language::Text(Pages() > 1 ? "LEFT / RIGHT: Achievements    " : "") + std::string(Button("B", "ESC")) + language::Text(": Back"));
        return Achievements(ctx, menu, canvas, g_page - first);
    }
    if (!Free(menu)) return;
    const uint32_t font = R32(canvas + kFont), colour = R32(canvas + kColor);
    if (const Ref small = Get<Ref>(canvas, "ETextFont")) W32(canvas + kFont, small);
    SetColour(ctx, canvas, kTitle);
    const uint32_t text = GuestText(Hint());
    const int w = TextWidth(ctx, canvas, text);
    Draw(ctx, canvas, 600 - w, 20, text);
    cursor::Add({600 - w - 6, 14, w + 12, 26, {}, {{kBack}}, false, true});
    W32(canvas + kFont, font);
    W32(canvas + kColor, colour);
}};
script::Hook g_pause_keys{"EchelonMainHUD.s_GameMenu.KeyEvent", [](script::Frame& f) {
    const uint32_t menu = MenuOf(f.self);
    const std::string key = f.Get<std::string>("Key");
    const int action = f.Get<int>("Action");
    const bool back = Is(key, {"BackButton"});
    if (!Pages()) g_open = false;
    if (!g_open && !(back && menu && Pages() && Free(menu))) return f.Original();
    if (g_open && action == int(kPress))
        if (const int by = Is(key, {"DPadLeft", "AnalogLeft"}) ? -1 : Is(key, {"DPadRight", "AnalogRight"}) ? 1 : 0) {
            g_page = (g_page + by + Pages()) % Pages();
            Sound(script::Context(), menu, kMoveSound, 3);
        }
    if (action == int(kPress)) g_pressed = true;
    if (action == int(kRelease) && g_pressed && (back || Is(key, {"Duck", "Interaction", "FullInventory"}))) {
        g_pressed = false;
        g_open = !g_open;
        g_page = 0;
        Sound(script::Context(), menu, kSelectSound, 3);
    }
    f.Return(true);
}};

}  // namespace

void achievements::Box(X86Context& ctx, uint32_t menu, uint32_t canvas, int x, int y, int w, int h) {
    Fill(ctx, menu, canvas, x + 4, y + 4, w - 8, h - 8, 225);
    menu_ui::Frame(ctx, menu, canvas, x, y, w, h, 0);
}
