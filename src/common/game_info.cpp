#include <string>

#include "app/app.h"
#include "app/panel.h"
#include "common/bindings.h"
#include "common/enhanced.h"
#include "common/extras.h"
#include "common/language.h"
#include "common/mouse.h"
#include "kernel/kernel.h"

extern bool g_sc_skip_intro;  // src/game/hooks.cpp
extern bool g_sc_hold_to_skip;
void ScPadInput(int port, input::Pad& pad);  // pad_input.cpp: keyboard and scripted pad

float ScFrameAspect();  // src/game/hooks.cpp

static bool Message(void* hwnd, uint32_t msg, uintptr_t wp, intptr_t lp, intptr_t* result) {
    constexpr uint32_t kKeyDown = 0x100, kSysKeyDown = 0x104;  // WM_KEYDOWN, WM_SYSKEYDOWN
    // an Esc for an answer does not close the panel
    if (bindings::Capturing() && (msg == kKeyDown || msg == kSysKeyDown)) return *result = 0, true;
    return app::panel::Message(hwnd, msg, wp, lp, result) || mouse::Message(msg, wp, lp, result);
}

// ---- Settings page: the port's own rows

static void DisplayRows() {
    static const char* const kNames[] = {"AUTOMATIC", "ON", "OFF"};
    if (int step = app::panel::OptionRow("WIDESCREEN", kNames[app::g_widescreen < 3 ? app::g_widescreen : 0])) {
        app::g_widescreen = uint32_t(app::panel::Wrap(int(app::g_widescreen), step, 3));
        app::Save();
    }
}

static void FlagRow(const char* label, bool& flag, const char* on = "ON", const char* off = "OFF") {
    if (!app::panel::OptionRow(label, flag ? on : off)) return;
    flag = !flag;
    app::Save();
}

static void PercentRow(const char* label, uint32_t& value, uint32_t to = 400) {
    if (int step = app::panel::OptionRow(label, (std::to_string(value) + "%").c_str())) {
        value = uint32_t(app::panel::StepRange(int(value), 10, int(to), 10, step));
        app::Save();
    }
}

static void GameRows() {
    app::panel::Section("GAME");
    language::Row();
    PercentRow("MOUSE SENSITIVITY", mouse::sensitivity);
    PercentRow("VERTICAL SENSITIVITY", mouse::vertical, 200);
    PercentRow("AIM SENSITIVITY", mouse::aim, 200);
    PercentRow("SCOPE SENSITIVITY", mouse::scope, 200);
    FlagRow("INVERT MOUSE", mouse::invert_y);
    FlagRow("INVERT MOUSE X", mouse::invert_x);
    if (app::panel::OptionRow("KEYS", "CHANGE")) app::panel::Open("CONTROLS");
    FlagRow("SKIP INTRO VIDEOS", g_sc_skip_intro);
    FlagRow("SKIP MISSION VIDEOS", g_sc_hold_to_skip, "HOLD A", "PRESS A");
}

static void RestoreGameRows() {
    mouse::sensitivity = mouse::vertical = mouse::aim = mouse::scope = 100;
    mouse::invert_x = mouse::invert_y = false;
    language::Restore();
    g_sc_skip_intro = true;
    g_sc_hold_to_skip = true;
}

static void Init() {
    language::Start();
    app::panel::SetColors({  // the green of the game's own screens
        .background = {0.04f, 0.06f, 0.03f, 0.96f},
        .border = {0.52f, 0.62f, 0.36f, 0.90f},
        .line = {0.52f, 0.62f, 0.36f, 0.45f},
        .text = {0.76f, 0.86f, 0.56f, 1.0f},
        .heading = {0.90f, 0.97f, 0.76f, 1.0f},
        .selected = {0.25f, 0.32f, 0.16f, 1.0f},
        .tab = {0.10f, 0.13f, 0.07f, 1.0f},
        .tab_hovered = {0.22f, 0.28f, 0.14f, 1.0f},
        .button = {0.13f, 0.17f, 0.09f, 1.0f},
        .button_hovered = {0.35f, 0.44f, 0.22f, 1.0f},
    });
    app::panel::AddRows({"RESOLUTION", DisplayRows, [] { app::g_widescreen = 0; }});
    app::panel::AddRows({"AUDIO MODE", GameRows, RestoreGameRows});
    extras::AddRows();
    extras::StartRenderer();
    bindings::AddTab();
    enhanced::AddTab();
}

static void LoadOwn(const void* table) {
    bindings::Load(table);
    enhanced::Load(table);
}

static void SaveOwn(void* table) {
    bindings::Save(table);
    enhanced::Save(table);
}

// what the runtime asks of the game; strings must be set, hooks may stay null
const app::GameInfo app::kGame = {
    .title = L"Tom Clancy's Splinter Cell",
    .short_title = L"Splinter Cell",
    .name = L"SplinterCell",
    .log = "splintercell",
    .settings = "settings.toml",
    .splash = L"splash",
    .missing = L"Put the game in the assets folder: its disc image (.iso), or default.xbe with its folders beside it.",
    .images = {{"default.xbe", "SplinterCell"}},
    .options = {{"language", nullptr, &language::setting},
                {"skip_intro", &g_sc_skip_intro, nullptr},
                {"hold_to_skip", &g_sc_hold_to_skip, nullptr},
                {"widescreen", nullptr, &app::g_widescreen},
                {"fov", nullptr, &extras::fov},
                {"shadow_resolution", nullptr, &extras::shadow_resolution},
                {"shadow_distance", nullptr, &extras::shadow_distance},
                {"shadow_filter", nullptr, &extras::shadow_filter},
                {"ambient_occlusion", nullptr, &extras::ambient_occlusion},
                {"shader_model", nullptr, &extras::shader_model},
                {"mouse_sensitivity", nullptr, &mouse::sensitivity},
                {"mouse_sensitivity_vertical", nullptr, &mouse::vertical},
                {"aim_sensitivity", nullptr, &mouse::aim},
                {"scope_sensitivity", nullptr, &mouse::scope},
                {"mouse_invert_x", &mouse::invert_x, nullptr},
                {"mouse_invert_y", &mouse::invert_y, nullptr}},
    .above_60_warning = "Going higher than 60 f.p.s. may break the physics and A.I.",
    .load = LoadOwn,
    .save = SaveOwn,
    .init = Init,
    .loaded = nullptr,
    .window = mouse::Start,
    .message = Message,
    .ui = app::panel::Draw,
    .pad = ScPadInput,
    .rumble = nullptr,
    .frame_aspect = ScFrameAspect,
    .language = language::Console,
};
