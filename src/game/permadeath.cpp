// Permadeath, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa): EPlayerController.uc SetProfileDeletion and RestartProgression. Only
// for a profile made with it, see profile_mode.cpp: a mission failed after the training starts its progress over.
//
// The list of levels goes back to its first, the three slots are empty, and the latest checkpoint is put aside as *.old, so
// that the game offers none. Not one file is deleted. Best ratings and achievements stay. It is done at once, when Sam dies or the
// mission fails, and once more when a level of the profile begins if the program ended in the middle of it.
#include <filesystem>
#include <system_error>

#include "core/log.h"
#include "menu.h"
#include "mission_stats.h"
#include "profile_file.h"
#include "profile_mode.h"
#include "script.h"
#include "unreal.h"

using namespace kernel;
using namespace menu_ui;
namespace fs = std::filesystem;
using script::Get;
using script::Ref;

namespace {

constexpr uint32_t kInfo = 0x764;
constexpr uint32_t kLabels = 0x29C, kMaps = 0x2C0, kDone = 0x2E4, kList = 0x2E8;  // of a player's information
constexpr uint32_t kSlots = 3, kStrings = 13, kString = 12;

bool g_over = false;

void Empty(uint32_t string) {  // one of the engine's: with no length its text does not count
    W32(string + 4, 0);
    if (const uint32_t text = R32(string)) W32(text, 0);
}

void StartOver() {
    if (g_over) return;
    const Ref player = script::Player();
    const uint32_t info = player ? R32(player + kInfo) : 0, menu = player ? Get<Ref>(player, "myHUD.GameMenuHUD") : 0;
    if (info) profile_file::Use(info);  // the rules of this very profile
    if (!profile_mode::Permadeath()) return;
    if (!info || !menu || profile_file::Stem().empty() || !R32(info + kDone)) return;  // none of it before the profile has been read
    g_over = true;
    profile_file::Set("failed", 1);
    profile_file::Set("run", "");
    for (const char* key : {"missions", "deaths", "no_rifle", "no_alarm", "few_killed", "no_medkit"}) profile_file::Set(key, "");
    profile_file::Save();

    for (uint32_t i = 0; i < kSlots; ++i) {
        Empty(info + kLabels + kString * i);
        Empty(info + kMaps + kString * i);
    }
    for (uint32_t i = 1; i < kStrings; ++i) Empty(info + kList + kString * i);
    W32(info + kDone, 1);
    This(script::Context(), 0x172A42, menu, {});  // the game writes the profile

    for (const char* ending : {".sg4", ".ck4", ".sg4.ext"}) {
        fs::path from = profile_file::Stem(), to = from;
        from += ending;
        to += std::string(ending) + ".old";
        std::error_code ec;
        if (!fs::exists(from, ec)) continue;
        fs::rename(from, to, ec);
        if (ec) LOGE("permadeath: %s stays, %s", from.filename().string().c_str(), ec.message().c_str());
    }
    profile_file::Set("failed", "");
    profile_file::Save();
    LOGR("permadeath: the profile starts over");
}

bool Counts() { return stats::Mission(script::MapName()) > 0; }

script::Hook g_dead{"EPlayerController.s_Dead.BeginState", [](script::Frame& f) {
    f.Original();
    if (Counts() && !stats::Now().complete) StartOver();
}};
script::Hook g_end{"EPlayerController.EndMission", [](script::Frame& f) {
    f.Original();
    const bool complete = f.Get<bool>("bMissionComplete");  // now: mission_end.cpp has its say on it
    if (!complete && Counts() && !stats::Now().complete) StartOver();
}};
script::OnLevel g_level{[](bool) { g_over = false; }};

// A mission can be begun again from the page of a failed one, and its save may still be somewhere; the profile that lost its
// progress has only the training. Out of any other mission, then, as EXIT on the pause menu does it (0x15F1D3)
script::Tick g_tick{[](const script::Moment& m) {
    static float seconds = 0;
    const Ref player = script::Player();
    const uint32_t info = player ? R32(player + kInfo) : 0;
    const bool unfinished = !g_over && profile_file::Number("failed") != 0;
    if (g_over || !info || !Counts() || !(unfinished || R32(info + kDone) == 1) || !profile_mode::Permadeath()) {
        seconds = 0;
        return;
    }
    if ((seconds += m.seconds) < 1) return;
    seconds = 0;
    if (unfinished) {
        StartOver();
        g_over = false;
        seconds = 1;  // and out of the mission with the next frame, before Elite makes its save
        return;
    }
    const Ref menu = Get<Ref>(player, "myHUD.GameMenuHUD");
    if (!menu || unreal::StateOf(Get<Ref>(player, "myHUD")) == "s_MainMenu") return;  // he is there
    LOGR("permadeath: this mission is not open to the profile");
    const uint32_t level = R32(menu + 0x5C);
    W32(level + 0x530, R32(level + 0x530) | 1);
    const uint32_t audio = R32(R32(R32(menu + 0x60) + 0x3C) + 0x4C);
    if (audio) Virtual(script::Context(), audio, 0x10C, {});
    script::GotoState(Get<Ref>(menu, "Owner"), "s_MainMenu");
}};

script::Hook g_draw{"EGameMenuHUD.s_MissionFailed.PostRender", [](script::Frame& f) {
    f.Original();
    const uint32_t canvas = f.Get<Ref>("Canvas");
    if (!g_over || !canvas) return;
    X86Context& ctx = script::Context();
    const uint32_t font = R32(canvas + kFont), colour = R32(canvas + kColor);
    if (const Ref small = Get<Ref>(canvas, "ETextFont")) W32(canvas + kFont, small);
    Virtual(ctx, canvas, kSetColor, {200, 200, 200, 0xFF});
    constexpr const char* kText = "Permadeath: this profile starts over";
    const int w = TextWidth(ctx, canvas, GuestText(kText));
    Draw(ctx, canvas, 320 - w / 2, 366, GuestText(kText));
    W32(canvas + kFont, font);
    W32(canvas + kColor, colour);
}};

}  // namespace
