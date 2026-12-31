// MISSION FAILED offers what to do next, and MISSION COMPLETE stays until a key is pressed. From Enhanced SC (MIT, (c) 2026
// Joshhhuaaa; EGameMenuHUD.uc, s_MissionFailed; EPlayerController.uc, RestartMission and QuitToMainMenu;
// src/fixes/mission_complete_timer.cpp). The game waits 13 seconds or for a key, and then opens its page of saved games, or goes on
// to the next mission. The training's own page is left as it is.
//
// The game's pages are native; the script's functions that call them are what stands between here.
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "common/controls.h"
#include "common/enhanced.h"
#include "core/host_file.h"
#include "core/log.h"
#include "cursor.h"
#include "menu.h"
#include "mission_stats.h"
#include "profile_mode.h"
#include "script.h"

using namespace kernel;
using namespace menu_ui;
using script::Ref;
namespace fs = std::filesystem;

namespace {

enhanced::Option g_menu{"MENUS", "mission_failed_menu", "MENU AT MISSION FAILED", true};

// of a menu
constexpr uint32_t kTimer = 0x454;     // the page's seconds
constexpr uint32_t kFailed = 0x504;    // bit 0: a key was pressed, the page goes
constexpr uint32_t kAnswer = 0x384;    // 0 for YES
constexpr uint32_t kController = 0x294, kInfo = 0x764;
constexpr uint32_t kX = 0xA, kY = 0xB;
constexpr float kHold = 12;            // the game goes on by itself at 13

// a player's information
constexpr uint32_t kName = 0x288, kMaps = 0x2C0, kFolder = 0x384, kStringSize = 12, kSlots = 3;

constexpr float kAppears = 2, kFades = 0.5f;

enum class Ask { Nothing, Restart, Quit };

float g_seconds = 0;
Ask g_ask = Ask::Nothing;
bool g_done = false;  // something was chosen

struct Save {
    std::string file, map;  // the game's path
};
Save g_save;
bool g_only_quit = false;  // Permadeath: the profile starts over, there is nothing to go back to

std::string Text(uint32_t p) {
    std::string s;
    for (uint16_t c; p && s.size() < 260 && (c = R16(p)); p += 2) s += c < 256 ? char(c) : '?';
    return s;
}
std::string String(uint32_t at) { return R32(at + 4) ? Text(R32(at)) : std::string(); }

constexpr uint32_t kLongest = 400;
uint32_t WideText(const std::string& s) {  // for the engine, good until the next one
    static const uint32_t at = mem::AllocSystem(2 * kLongest);
    const uint32_t n = std::min(uint32_t(s.size()), kLongest - 1);
    for (uint32_t i = 0; i <= n; ++i) W16(at + 2 * i, i < n ? uint8_t(s[i]) : 0);
    return at;
}

// the newest of the profile's saves that is whole: the three slots, and the latest checkpoint, which checkpoint.cpp keeps as the
// fourth
void FindSave(X86Context& ctx, uint32_t menu) {
    g_save = {};
    const uint32_t info = R32(R32(menu + kController) + kInfo);
    if (!info) return;
    const std::string start = String(info + kFolder) + String(info + kName);
    if (String(info + kFolder).empty() || String(info + kName).empty()) return;
    struct Found : Save {
        fs::file_time_type when;
    };
    std::vector<Found> all;
    for (uint32_t i = 0; i <= kSlots; ++i) {
        const std::string file = start + ".sg" + std::to_string(i + 1);
        const fs::path here = ResolvePath("\\??\\" + file, 0);
        std::error_code ec;
        if (!fs::is_regular_file(here, ec)) continue;
        const fs::file_time_type when = fs::last_write_time(here, ec);
        std::string map;
        if (i < kSlots) map = String(info + kMaps + kStringSize * i);
        else {
            std::ifstream about(ResolvePath("\\??\\" + start + ".ck4", 0), std::ios::binary);
            std::getline(about, map);
            if (!map.empty() && map.back() == '\r') map.pop_back();
        }
        if (!ec && !map.empty()) all.push_back({{file, map}, when});
    }
    std::sort(all.begin(), all.end(), [](const Found& a, const Found& b) { return a.when > b.when; });
    for (const Found& save : all) {
        // 0x67DE0, the game's own look at a save's signature (path, 0; cdecl): 4 if it is right
        if (CallGuest(ctx, 0x67DE0, {WideText(save.file), 0}) != 4) continue;
        g_save = save;
        return;
    }
}

// a command of the engine's, by an actor: 0x15DE4A (this = actor; result, command, both strings of the engine's; ret 8)
void Command(X86Context& ctx, uint32_t actor, const std::string& s) {
    static const uint32_t at = mem::AllocSystem(2 * kStringSize);
    const uint32_t result = at, command = at + kStringSize, n = std::min(uint32_t(s.size()), kLongest - 1);
    for (uint32_t i = 0; i < 3; ++i) W32(result + 4 * i, 0);
    W32(command, WideText(s));
    W32(command + 4, n + 1);
    W32(command + 8, n + 1);
    LOGR("mission failed: %s", s.c_str());
    This(ctx, 0x15DE4A, actor, {result, command});
    This(ctx, 0x116C0, result, {});
}

bool SameMap(const std::string& a, const std::string& b) { return !_stricmp(a.c_str(), b.c_str()); }

// as the game's page does it at 0x16A429
void Load(X86Context& ctx, uint32_t menu) {
    if (SameMap(g_save.map, script::MapName())) {
        This(ctx, 0x172A42, menu, {});  // writes the profile
        Command(ctx, menu, "LOADGAME FILENAME=" + g_save.file);
    } else Command(ctx, menu, "TRAVEL MAPNAME=" + g_save.map + " SAVEGAME=" + g_save.file);
}

// The game's list of missions, each with the map of its first part: count lines of 28 bytes, the name of the map at 4. A map's
// name starts with the numbers of its mission and of its part: 1_2_ belongs together
std::string FirstPart() {
    constexpr uint32_t kList = 0x2D66C4, kCount = 0x2D5E4C, kLine = 0x1C, kMap = 4;
    const std::string map = script::MapName();
    const size_t first = map.find('_'), second = first == std::string::npos ? first : map.find('_', first + 1);
    const uint32_t list = R32(kList), count = std::min(R32(kCount), 64u);
    if (second == std::string::npos || !list) return map;
    for (uint32_t i = 0; i < count; ++i) {
        const std::string other = Text(R32(list + kLine * i + kMap));
        if (other.size() > second && !_strnicmp(other.c_str(), map.c_str(), second + 1)) return other;
    }
    return map;
}

// 0x15F1D3, EXIT on the pause menu's page: the level is over, on to the main menu; the sounds stop as at 0x15C9B0
void Quit(X86Context& ctx, uint32_t menu) {
    const uint32_t level = R32(menu + 0x5C);
    W32(level + 0x530, R32(level + 0x530) | 1);
    const uint32_t audio = R32(R32(R32(menu + 0x60) + 0x3C) + 0x4C);
    if (audio) Virtual(ctx, audio, 0x10C, {});
    script::GotoState(script::Get<Ref>(menu, "Owner"), "s_MainMenu");
}

int Alpha() { return int(std::clamp((g_seconds - kAppears) / kFades, 0.0f, 1.0f) * 255); }
bool Ready() { return g_seconds >= kAppears + kFades; }

void Start(Ask what, X86Context& ctx, uint32_t menu) {
    g_ask = what;
    W32(menu + kAnswer, 1);  // NO
    Sound(ctx, menu, kSelectSound, 3);
}

script::Hook g_begin{"EGameMenuHUD.s_MissionFailed.BeginState", [](script::Frame& f) {
    g_seconds = 0;
    g_ask = Ask::Nothing;
    g_done = false;
    g_only_quit = profile_mode::Permadeath() && stats::Mission(script::MapName()) > 0;
    if (g_only_quit) g_save = {};
    else FindSave(script::Context(), f.self);
    f.Original();
}};

script::Hook g_tick{"EGameMenuHUD.s_MissionFailed.Tick", [](script::Frame& f) {
    if (g_menu.On() && !g_done) {
        g_seconds += f.Get<float>("DeltaTime");
        if (GF(f.self + kTimer) > kHold) W32(f.self + kTimer, Bits(kHold));
    }
    f.Original();
}};

script::Hook g_key{"EGameMenuHUD.s_MissionFailed.KeyEvent", [](script::Frame& f) {
    if (!g_menu.On()) return f.Original();
    f.Return(true);
    X86Context& ctx = script::Context();
    const uint32_t menu = f.self, event = uint32_t(f.Get<int>("Action"));
    const uint32_t key = CallGuest(ctx, 0x12A2F0, {GuestRaw(f.Get<std::string>("Key"))});  // the menus' number of a key
    if (g_done || !Ready()) return;
    if (g_ask != Ask::Nothing) {
        const bool leave = event == kRelease && (key == kB || key == kBack);
        const uint32_t answer = leave ? 1 : This(ctx, 0x16F005, menu, {0, key, event, Bits(f.Get<float>("Delta"))});
        if (leave) Sound(ctx, menu, kSelectSound, 3);
        if (answer > 1) return;
        const Ask asked = g_ask;
        g_ask = Ask::Nothing;
        if (answer) return;
        g_done = true;
        if (asked == Ask::Restart) Command(ctx, menu, "TRAVEL MAPNAME=" + FirstPart());
        else Quit(ctx, menu);
        return;
    }
    if (event != kRelease) return;
    if (g_only_quit) {
        if (key == kA || key == kStart || key == kB || key == kBack) {
            g_done = true;
            Sound(ctx, menu, kSelectSound, 3);
            Quit(ctx, menu);
        }
        return;
    }
    if (key == kA || key == kStart) {
        if (g_save.file.empty()) return;
        g_done = true;
        Sound(ctx, menu, kSelectSound, 3);
        Load(ctx, menu);
    } else if (key == kY) {
        // where the game's own page ends: past its 7th second with a key pressed it opens the saved games
        g_done = true;
        Sound(ctx, menu, kSelectSound, 3);
        W32(menu + kFailed, R32(menu + kFailed) | 1);
        W32(menu + kTimer, Bits(7.5f));
    } else if (key == kX) Start(Ask::Restart, ctx, menu);
    else if (key == kB || key == kBack) Start(Ask::Quit, ctx, menu);
}};

script::Hook g_draw{"EGameMenuHUD.s_MissionFailed.PostRender", [](script::Frame& f) {
    if (!g_menu.On() || g_done) return f.Original();
    X86Context& ctx = script::Context();
    const uint32_t menu = f.self, canvas = f.Get<Ref>("Canvas");
    // its line about the A button is only drawn before a key was pressed
    const uint32_t failed = R32(menu + kFailed);
    W32(menu + kFailed, failed | 1);
    f.Original();
    W32(menu + kFailed, failed);
    const int alpha = Alpha();
    if (!alpha || !canvas) return;

    const bool keys = controls::KeyboardLast();
    // the menus' keys are fixed (common/pad_input.cpp), whatever the player's own keys for the play are
    const std::array<std::array<const char*, 3>, 4> lines = {{{"A", "ENTER", "LOAD THE LAST SAVE"},
                                                              {"Y", "R", "LOAD A GAME"},
                                                              {"X", "Q", "RESTART THE MISSION"},
                                                              {"B", "ESC", "QUIT TO THE MAIN MENU"}}};
    constexpr uint32_t kKeys[] = {kA, kY, kX, kB};
    const size_t from = g_only_quit ? 3 : g_save.file.empty() ? 1 : 0;
    constexpr int kTop = 390, kPitch = 16, kMiddle = 320;
    // a black field: 0x14D890 (this = canvas; x, y, width, height, color, alpha, a set of textures; ret 28)
    static const uint32_t black = [] {
        const uint32_t at = mem::AllocSystem(4);
        W32(at, 0);
        return at;
    }();
    auto dark = [&](int y, int h, int a) { This(ctx, 0x14D890, canvas, {0, uint32_t(y), 640, uint32_t(h), black, uint32_t(a), R32(menu + 0x2A0)}); };
    dark(kTop - 3, int(lines.size() - from) * kPitch + 6, 100 * alpha / 255);
    W32(canvas + kFont, R32(canvas + kBigFont));
    int y = kTop;
    for (size_t i = from; i < lines.size(); ++i, y += kPitch) {
        const uint32_t text = GuestText(std::string(lines[i][keys ? 1 : 0]) + ": " + language::Text(lines[i][2]));
        const int w = TextWidth(ctx, canvas, text), x = kMiddle - w / 2;
        const bool lit = Ready() && g_ask == Ask::Nothing && cursor::Over(x - 8, y, w + 16, kPitch);
        const uint32_t grey = lit || !cursor::Over(0, 0, 640, 480) ? 0xFF : 0x58;  // full from 0x80 on
        Virtual(ctx, canvas, kSetColor, {grey, grey, grey, uint32_t(alpha)});
        Draw(ctx, canvas, x, y, text);
        if (Ready()) cursor::Add({x - 8, y, w + 16, kPitch, {}, {{kKeys[i]}}});
    }
    cursor::PageDone(menu);
    if (g_ask == Ask::Nothing) return;
    dark(0, 480, 150);
    // the game's YES / NO box; see quit_button.cpp
    This(ctx, 0x172D6E, menu, {canvas, 0, GuestText(g_ask == Ask::Restart ? "Restart the mission from its beginning?" : "Quit to the main menu?"), 0, 0, 0, 0, 0, 0});
}};

// Its line PRESS A goes after 5 seconds, and the page after 13, which is also the time the key sets
script::Hook g_complete{"EGameMenuHUD.s_MissionComplete.Tick", [](script::Frame& f) {
    constexpr float kLine = 4.9f;
    if (const float seconds = GF(f.self + kTimer); seconds > kLine && seconds < 12.9f) W32(f.self + kTimer, Bits(kLine));
    f.Original();
}};

}  // namespace
