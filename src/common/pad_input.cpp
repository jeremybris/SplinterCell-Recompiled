// Keyboard and mouse as the controller in port 0, and scripted input for unattended testing.
//
// In play the keys are the player's own (bindings.h). In a menu they are fixed: arrows or W A S D (D-pad), Enter or Space A,
// Esc, Backspace or the right button B, Q X, R Y, F1 BACK, P START; the left button and the wheel are the menus' cursor's
// (src/game/cursor.cpp). A key keeps the meaning it was pressed with until it is let go, so the Esc that pauses does not
// also back out. All of it is merged with a real controller.
//
// Walking speeds, the lock pick's diagonals and a gadget's Esc are after SCDA-XBERecomp's core/input.cpp (MIT, (c) 2026
// TGP482, Joshhhuaaa).
//
// Script: set SC_INPUT_SCRIPT to a text file of lines "<from seconds> <to seconds> <NAME>", times counted from the
// first poll, or from SC_INPUT_T0 (Unix time in milliseconds) when that is set: so a
// script carries on across a restart of the process. With SC_INPUT_LEVEL=1 they count from the first frame of a level, as those
// of SC_SCRIPT_DO do, and START and A are pressed until then, for the page before a mission. Names: UP DOWN LEFT RIGHT START BACK LTHUMB RTHUMB A B X Y BLACK WHITE LT RT LS_UP LS_DOWN LS_LEFT
// LS_RIGHT RS_UP RS_DOWN RS_LEFT RS_RIGHT, and MOUSE:<x>:<y>, counts spread over the step. For the keyboard and mouse:
// KEY:<name>, a key or button by its name in bindings.cpp with _ for a space (KEY:W, KEY:ESC, KEY:LMB); at the first of the
// two times WHEEL:<notches>, up positive, CURSOR:<x>:<y>, pixels of the window, and CLICK.
// Lines starting with # are skipped; "@2 " before a line: only in the second level of this run of the game. The script works without the window focus.
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "app/app.h"
#include "app/panel.h"
#include "common/bindings.h"
#include "common/controls.h"
#include "common/enhanced.h"
#include "common/mouse.h"
#include "core/input.h"
#include "core/log.h"

namespace {

enum : uint16_t { kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kStart = 16, kBack = 32, kLThumb = 64, kRThumb = 128 };
enum { kA, kB, kX, kY, kBlack, kWhite, kLT, kRT };

struct Step {
    double from, to;
    uint16_t buttons;
    int analog;  // index, -1 none
    int lx, ly;  // -1, 0, 1
    int rx = 0, ry = 0;
    float mx = 0, my = 0;  // mouse counts still to give
    int key = 0;           // held
    enum Once { kNone, kWheel, kCursor, kClick } once = kNone;  // done at from; mx, my are the notches or the place
    int level = 0;  // only in this one
};

std::vector<Step> g_script;
bool g_script_loaded = false;
int g_level = 0;  // how many this run has begun: each is a new process, which inherits the count
std::chrono::steady_clock::time_point g_start;

void LoadScript() {
    g_script_loaded = true;
    g_start = std::chrono::steady_clock::now();
    if (const char* t0 = std::getenv("SC_INPUT_T0"); t0 && *t0) {
        using namespace std::chrono;
        auto since = system_clock::now().time_since_epoch() - milliseconds(std::atoll(t0));
        g_start -= duration_cast<steady_clock::duration>(since);
    }
    if (std::getenv("SC_INPUT_LEVEL")) g_start = std::chrono::steady_clock::time_point::max();
    const char* path = std::getenv("SC_INPUT_SCRIPT");
    if (!path || !*path) return;
    FILE* f = std::fopen(path, "r");
    if (!f) {
        LOGE("input script: cannot open %s", path);
        return;
    }
    static const struct {
        const char* name;
        uint16_t buttons;
        int analog, lx, ly;
    } kNames[] = {{"UP", kUp, -1, 0, 0},        {"DOWN", kDown, -1, 0, 0},     {"LEFT", kLeft, -1, 0, 0},
                  {"RIGHT", kRight, -1, 0, 0},  {"START", kStart, -1, 0, 0},   {"BACK", kBack, -1, 0, 0},
                  {"LTHUMB", kLThumb, -1, 0, 0}, {"RTHUMB", kRThumb, -1, 0, 0}, {"A", 0, kA, 0, 0},
                  {"B", 0, kB, 0, 0},           {"X", 0, kX, 0, 0},            {"Y", 0, kY, 0, 0},
                  {"BLACK", 0, kBlack, 0, 0},   {"WHITE", 0, kWhite, 0, 0},    {"LT", 0, kLT, 0, 0},
                  {"RT", 0, kRT, 0, 0},         {"LS_UP", 0, -1, 0, 1},        {"LS_DOWN", 0, -1, 0, -1},
                  {"LS_LEFT", 0, -1, -1, 0},    {"LS_RIGHT", 0, -1, 1, 0}};
    static const struct {
        const char* name;
        int rx, ry;
    } kRight[] = {{"RS_UP", 0, 1}, {"RS_DOWN", 0, -1}, {"RS_LEFT", -1, 0}, {"RS_RIGHT", 1, 0}};
    char line[128], name[48];
    while (std::fgets(line, sizeof(line), f)) {
        double from, to;
        int level = 0, skip = 0;
        if (std::sscanf(line, "@%d %n", &level, &skip) == 1) std::memmove(line, line + skip, std::strlen(line + skip) + 1);
        const size_t before = g_script.size();
        if (line[0] == '#' || std::sscanf(line, "%lf %lf %47s", &from, &to, name) != 3) continue;
        if (float mx, my; std::sscanf(name, "MOUSE:%f:%f", &mx, &my) == 2) g_script.push_back({from, to, 0, -1, 0, 0, 0, 0, mx, my});
        Step step{from, to, 0, -1, 0, 0};
        if (!std::strncmp(name, "KEY:", 4)) {
            std::string key = name + 4;
            std::replace(key.begin(), key.end(), '_', ' ');
            step.key = bindings::KeyByName(key);
            if (!step.key) LOGE("input script: no key %s", key.c_str());
        }
        if (std::sscanf(name, "WHEEL:%f", &step.mx) == 1) step.once = Step::kWheel;
        if (std::sscanf(name, "CURSOR:%f:%f", &step.mx, &step.my) == 2) step.once = Step::kCursor;
        if (!std::strcmp(name, "CLICK")) step.once = Step::kClick;
        if (step.key || step.once) g_script.push_back(step);
        for (auto& n : kNames)
            if (!std::strcmp(n.name, name)) g_script.push_back({from, to, n.buttons, n.analog, n.lx, n.ly});
        for (auto& n : kRight)
            if (!std::strcmp(n.name, name)) g_script.push_back({from, to, 0, -1, 0, 0, n.rx, n.ry});
        for (size_t i = before; i < g_script.size(); ++i) g_script[i].level = level;
    }
    std::fclose(f);
    LOGR("input script: %zu steps from %s", g_script.size(), path);
}

#ifndef _WIN32
// the runtime's window keeps the keys by their Windows codes
enum { VK_LBUTTON = 0x01, VK_RBUTTON = 0x02, VK_BACK = 0x08, VK_RETURN = 0x0D, VK_ESCAPE = 0x1B, VK_SPACE = 0x20, VK_LEFT = 0x25,
       VK_UP = 0x26, VK_RIGHT = 0x27, VK_DOWN = 0x28, VK_DELETE = 0x2E, VK_NUMPAD0 = 0x60, VK_MULTIPLY = 0x6A, VK_DECIMAL = 0x6E,
       VK_F1 = 0x70, VK_OEM_MINUS = 0xBD };
#endif

int64_t NowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

bool HardwareKey(int vk) {
#ifdef _WIN32
    static std::atomic<int64_t> asked{0};  // all keys are read at once, so the window in front is asked for once
    static std::atomic<bool> focused{false};
    if (const int64_t now = NowMs(); now != asked) {
        DWORD pid = 0;
        HWND fg = GetForegroundWindow();
        focused = fg && GetWindowThreadProcessId(fg, &pid) && pid == GetCurrentProcessId();
        asked = now;
    }
    // this asks for the buttons as they are on the mouse, the window's messages for them as the player has set them
    if ((vk == VK_LBUTTON || vk == VK_RBUTTON) && GetSystemMetrics(SM_SWAPBUTTON)) vk ^= VK_LBUTTON | VK_RBUTTON;
    return focused && (GetAsyncKeyState(vk) & 0x8000);
#else
    return app::KeyHeld(vk);  // none without the keyboard focus
#endif
}

using controls::View;

constexpr int64_t kNever = -100000;
std::atomic<bool> g_script_key[256];
std::atomic<int64_t> g_notch_ms[2] = {kNever, kNever};  // the last one up, down
std::atomic<int> g_notches{0};    // not looked at yet, up positive
std::atomic<int64_t> g_click_ms{kNever};  // the last one nobody has taken
std::atomic<bool> g_click_began{false};
std::atomic<int64_t> g_keyboard_ms{kNever}, g_pad_ms{kNever};
std::atomic<bool> g_pad_there{false};
std::atomic<View> g_view{View::Menu};
std::atomic<int64_t> g_view_ms{kNever};
bool g_cursor_set = false;        // by the script
int g_cursor_x = 0, g_cursor_y = 0;

// game thread
int g_list_wheel = 0, g_keypad = -1;
unsigned g_wheel_claims = 0;  // a bit for each controls::WheelFor
bool g_esc_resumes = false;
std::string g_typed;
struct Own {  // an action the game's side asks for
    bool held = false;
    int64_t pressed_ms = kNever;
};
Own g_own[bindings::kTargets];
bool g_interacts = false;

bool WheelClaimed() { return g_wheel_claims && g_view != View::List && g_view != View::Menu && g_view != View::Typing; }

int16_t Axis(int dir, int16_t current, float speed = 1.0f) { return dir ? int16_t(std::lround(float(dir) * speed * 32767.0f)) : current; }

// ---- The script

void RunScript(input::Pad& p) {
    if (g_start == std::chrono::steady_clock::time_point::max()) {
        const int64_t t = NowMs() % 2000;
        if (t < 200) p.buttons |= kStart;
        if (t >= 1000 && t < 1200) p.analog[kA] = 0xFF;
        return;
    }
    const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_start).count();
    p.connected = true;
    bool keys[256] = {};
    for (Step& s : g_script) {
        if (s.level && s.level != g_level) continue;
        if (s.once && t >= s.from) {
            if (t < s.from + 1.0) {  // else it was for the program before this one
                if (s.once == Step::kWheel) controls::Wheel(s.mx);
                if (s.once == Step::kClick) controls::LeftButton(true), controls::LeftButton(false);
                if (s.once == Step::kCursor) controls::MouseUsed();
            }
            if (s.once == Step::kCursor) g_cursor_set = true, g_cursor_x = int(s.mx), g_cursor_y = int(s.my);
            s.from = 1e30;
            continue;
        }
        if (!s.once && (s.mx != 0 || s.my != 0) && t >= s.from) {  // the share due by now
            float part = t >= s.to ? 1.0f : float((t - s.from) / (s.to - s.from));
            mouse::Add(s.mx * part, s.my * part);
            controls::MouseUsed();
            s.mx -= s.mx * part;
            s.my -= s.my * part;
            s.from = t;
        }
        if (t < s.from || t >= s.to) continue;
        keys[s.key] = true;
        p.buttons |= s.buttons;
        if (s.analog >= 0) p.analog[s.analog] = 0xFF;
        p.lx = Axis(s.lx, p.lx);
        p.ly = Axis(s.ly, p.ly);
        p.rx = Axis(s.rx, p.rx);
        p.ry = Axis(s.ry, p.ry);
    }
    for (int vk = 1; vk < 256; ++vk) {
        if (vk == VK_LBUTTON && keys[vk] != g_script_key[vk]) controls::LeftButton(keys[vk]);
        g_script_key[vk] = keys[vk];
    }
}

// a press on the controller, not a stick that drifts, takes the prompts back from the keyboard
void NotePad(const input::Pad& p) {
    static bool was[18] = {};
    bool now[18];
    for (int i = 0; i < 8; ++i) now[i] = p.analog[i] >= 0x40, now[8 + i] = p.buttons >> i & 1;
    now[16] = std::max(std::abs(int(p.lx)), std::abs(int(p.ly))) > 20000;
    now[17] = std::max(std::abs(int(p.rx)), std::abs(int(p.ry))) > 20000;
    for (int i = 0; i < 18; ++i) {
        if (now[i] && !was[i]) g_pad_ms = NowMs();
        was[i] = now[i];
    }
}

// ---- The controller's layouts, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EGameInteraction.uc): its own, with a button to
// whistle, the back to the wall on the left stick and the scope on the right one, and that of the PlayStation version

enhanced::Option g_layout{"CONTROLS", "controller_layout", "CONTROLLER LAYOUT", {"XBOX", "ENHANCED", "PLAYSTATION"}, 0};
enum { kXbox, kEnhanced, kPlayStation };

// 0 to 7 are the analog buttons, 16 to 23 the pad's others in its order, more than that are a bindings::Target of ours
constexpr int kButtonBits = 16, kLeftStick = kButtonBits + 6, kRightStick = kButtonBits + 7, kOurs = 100;

int MeaningOf(int button, View view) {
    const int layout = g_layout.Value();
    if (layout == kXbox || (view != View::Walk && view != View::Aim && view != View::Full && view != View::List)) return button;
    const bool aim = view == View::Aim;
    if (layout == kPlayStation && button == kX) return kBlack;
    if (layout == kPlayStation && button == kBlack) return kX;
    if (view == View::List) return button;
    if (button == kWhite) return kOurs + bindings::kWhistle;
    if (button == kA && aim && !g_interacts) return kWhite;  // reloads
    if (button == kLeftStick && !aim) return kWhite;         // the back to the wall
    if (button == kRightStick && aim) return kOurs + bindings::kScope;
    return button;
}

int g_means[24];  // a button keeps the meaning it was pressed with
bool g_means_down[24] = {};

void Layout(input::Pad& p) {
    const input::Pad was = p;
    const View view = controls::CurrentView();
    for (int i = 0; i < 8; ++i) p.analog[i] = 0;
    p.buttons = 0;
    for (int b = 0; b < 24; ++b) {
        if (b >= 8 && b < kButtonBits) continue;
        const int value = b < 8 ? was.analog[b] : was.buttons >> (b - kButtonBits) & 1 ? 0xFF : 0;
        const bool down = value >= (b < 8 ? 0x20 : 1);
        if (down && !g_means_down[b]) {
            g_means[b] = MeaningOf(b, view);
            if (g_means[b] >= kOurs) g_own[g_means[b] - kOurs].pressed_ms = NowMs();
        }
        if (!down) g_means[b] = b;
        g_means_down[b] = down;
        const int as = g_means[b];
        if (as < 8) p.analog[as] = uint8_t(std::max(int(p.analog[as]), value));
        else if (as < kOurs && down) p.buttons |= uint16_t(1 << (as - kButtonBits));
    }
}

void LayoutHeld() {
    for (int b = 0; b < 24; ++b)
        if (g_means_down[b] && g_means[b] >= kOurs) g_own[g_means[b] - kOurs].held = true;
}

// ---- The keyboard

// what a key was pressed in, kept until it is let go
enum Mode : uint8_t { kUpNow, kPlay, kInMenu, kNotTheGames, kInList };
Mode g_mode[256] = {};
bool g_esc_starts = false;             // this Esc is START
int g_target[bindings::kActions];      // what each held action presses, -1 while it is up

// The walking speeds of the wheel. The game's own dead zone is 0.3 of the stick, so these come out as 0.2, 0.48, 0.66, 0.83
// and 1 there. Aiming moves only past 0.3 of that.
constexpr float kSpeeds[] = {0.44f, 0.638f, 0.759f, 0.879f, 1.0f};
constexpr float kSlowestAiming = 0.517f, kDeadZone = 0.3f;
int g_speed = int(std::size(kSpeeds)) - 1;

float Speed(View view, bool diagonal) {
    if (view != View::Walk && view != View::Aim) return 1.0f;
    float v = kSpeeds[g_speed];
    if (view == View::Aim) v = std::max(v, kSlowestAiming);
    // the dead zone is each axis's own, so past it a diagonal's two share the speed
    return diagonal && v < 1.0f ? kDeadZone + (v - kDeadZone) * 0.70710678f : v;
}

// Lock picking wants a quadrant of the stick, and tilts the pick as the stick moves inside it. So the move keys stand for the
// diagonals, up left, down left, down right and up right for W, A, S and D; the stick goes back part of the way when the key
// is let go, which is another tilt, and stays in the quadrant.
void PickLock(input::Pad& p, const int (&move)[8]) {
    static constexpr int kDiagonal[4][2] = {{-1, 1}, {1, -1}, {-1, -1}, {1, 1}};  // forward, back, left, right: x, y
    constexpr float kRest = 0.6f;
    static int last = -1;
    static int64_t last_ms = 0;
    if (NowMs() - last_ms > 500) last = -1;  // another lock
    last_ms = NowMs();
    if (std::max(std::abs(int(p.lx)), std::abs(int(p.ly))) > 8000) last = -1;  // the controller has it
    bool held = last >= 0 && move[last];
    for (int i = 0; i < 4 && !held; ++i)
        if (move[i]) last = i, held = true;
    if (last < 0) return;
    p.lx = Axis(kDiagonal[last][0], 0, held ? 1.0f : kRest);
    p.ly = Axis(kDiagonal[last][1], 0, held ? 1.0f : kRest);
}

int KeypadButton(int vk) {
    const int digit = vk >= '0' && vk <= '9' ? vk - '0' : vk >= VK_NUMPAD0 && vk <= VK_NUMPAD0 + 9 ? vk - VK_NUMPAD0 : -1;
    if (digit >= 0) return digit ? digit - 1 : 10;
    if (vk == VK_MULTIPLY || vk == VK_BACK || vk == VK_DELETE) return 9;
    return vk == VK_DECIMAL ? 11 : -1;
}

char TypedBy(int vk) {
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return char(vk);
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD0 + 9) return char('0' + vk - VK_NUMPAD0);
    if (vk == VK_OEM_MINUS) return '_';
    return vk == VK_BACK || vk == VK_RETURN || vk == VK_ESCAPE ? char(vk) : 0;
}

bool Arrow(int vk) { return vk >= VK_LEFT && vk <= VK_DOWN; }

// a key goes down
Mode Press(int vk, View view, bool play) {
    g_keyboard_ms = NowMs();
    if (vk == VK_ESCAPE) g_esc_starts = view == View::Menu && g_esc_resumes;
    if (view == View::Typing) {
        if (Arrow(vk)) return kInMenu;
        if (char c = TypedBy(vk); c && g_typed.size() < 32) g_typed += c;
        return kNotTheGames;
    }
    if (view == View::Keypad && play)
        if (int button = KeypadButton(vk); button >= 0) {
            g_keypad = button;
            return kNotTheGames;
        }
    return view == View::List ? kInList : play ? kPlay : kInMenu;
}

void Keyboard(input::Pad& p) {
    const View view = controls::CurrentView();
    const bool play = view != View::Menu && view != View::Typing;
    for (int vk = 1; vk < 256; ++vk) {
        if (!controls::KeyDown(vk)) g_mode[vk] = kUpNow;
        else if (!g_mode[vk]) g_mode[vk] = Press(vk, view, play);
        else if (g_mode[vk] == kInList && play && view != View::List) g_mode[vk] = kPlay;
    }
    const int notches = g_notches.exchange(0);
    if (view == View::List || view == View::Menu || WheelClaimed()) g_list_wheel = std::clamp(g_list_wheel + notches, -10, 10);
    else g_list_wheel = 0;

    for (Own& o : g_own) o.held = false;
    int move[8] = {};  // the left stick up, down, left, right, and the right one
    for (int i = 0; i < bindings::kActions; ++i) {
        const int target = bindings::Get(i).target;
        bool held = false, list = false;
        for (int s = 0; s < 2; ++s) {
            const int vk = bindings::Key(i, s);
            const bool wheel = vk == bindings::kWheelUp || vk == bindings::kWheelDown;
            if (wheel && (target == bindings::kFaster || target == bindings::kSlower)) {
                // each notch counts, however fast they come
                if ((view == View::Walk || view == View::Aim) && !WheelClaimed() && (vk == bindings::kWheelUp) == (notches > 0))
                    g_speed = std::clamp(g_speed + (target == bindings::kFaster ? 1 : -1) * std::abs(notches), 0, int(std::size(kSpeeds)) - 1);
                continue;
            }
            held |= g_mode[vk] == kPlay || (g_mode[vk] == kInList && !wheel);
            list |= g_mode[vk] == kInList;
        }
        if (!held) {
            g_target[i] = -1;
            continue;
        }
        if (g_target[i] < 0) {
            g_target[i] = target;
            const bool leave = view == View::BackOut || view == View::Keypad || view == View::Lockpick;
            if (target == bindings::kStart && leave) g_target[i] = 7;
            if (target == bindings::kFaster) g_speed = std::min(g_speed + 1, int(std::size(kSpeeds)) - 1);
            if (target == bindings::kSlower) g_speed = std::max(g_speed - 1, 0);
            if (target >= bindings::kPreviousGadget) g_own[target].pressed_ms = NowMs();
            if (target == bindings::kTextures) {
                app::Get().custom_textures = !app::Get().custom_textures;
                app::Save();
                LOGR("texture replacement %s", app::Get().custom_textures ? "on" : "off");
            }
        }
        const int t = g_target[i];
        if (t >= bindings::kPreviousGadget) g_own[t].held = true;
        if (t < bindings::kButtons) p.analog[t] = 0xFF;
        else if (t < bindings::kMove) p.buttons |= uint16_t(1 << (t - bindings::kButtons));
        else if (t < bindings::kLook && list) p.buttons |= uint16_t(1 << (t - bindings::kMove));  // the D-pad, in the same order
        else if (t < bindings::kFaster) move[t - bindings::kMove] = 1;
    }
    const int x = move[3] - move[2], y = move[0] - move[1];
    const float speed = Speed(view, x && y);
    if (view == View::BackOut) {  // its zoom, for the thrown cameras
        if (move[0] || controls::KeyDown(bindings::kWheelUp)) p.buttons |= kUp;
        if (move[1] || controls::KeyDown(bindings::kWheelDown)) p.buttons |= kDown;
    }
    if (view == View::Lockpick) PickLock(p, move);
    else p.lx = Axis(x, p.lx, speed), p.ly = Axis(y, p.ly, speed);
    p.rx = Axis(move[7] - move[6], p.rx);
    p.ry = Axis(move[4] - move[5], p.ry);

    static const struct {
        int vk;
        uint16_t button;
        int analog;  // -1 for a button
    } kMenu[] = {{'W', kUp, -1},        {'S', kDown, -1},       {'A', kLeft, -1},        {'D', kRight, -1},
                 {VK_UP, kUp, -1},      {VK_DOWN, kDown, -1},   {VK_LEFT, kLeft, -1},    {VK_RIGHT, kRight, -1},
                 {VK_RETURN, 0, kA},    {VK_SPACE, 0, kA},      {VK_ESCAPE, 0, kB},      {VK_BACK, 0, kB},
                 {VK_RBUTTON, 0, kB},   {'Q', 0, kX},           {'R', 0, kY},            {'P', kStart, -1},
                 {VK_F1, kBack, -1}};
    for (const auto& k : kMenu) {
        // an arrow goes through a list whatever it is bound to
        if (g_mode[k.vk] != kInMenu && !(g_mode[k.vk] == kInList && Arrow(k.vk))) continue;
        if (k.vk == VK_ESCAPE && g_esc_starts) {
            p.buttons |= kStart;
            continue;
        }
        p.buttons |= k.button;
        if (k.analog >= 0) p.analog[k.analog] = 0xFF;
    }
}

}  // namespace

// ---- controls.h

namespace controls {

void SetView(View view, bool esc_resumes, bool interacts) {
    g_esc_resumes = esc_resumes;
    g_interacts = interacts;
    if (view != g_view) LOGI("controls: view %d", int(view));
    g_view = view;
    g_view_ms = NowMs();
}

View CurrentView() {
    constexpr int64_t kStale = 250;  // a movie or a load has begun when the game has not read the pads for this long
    return NowMs() - g_view_ms > kStale ? View::Menu : g_view.load();
}

int LevelsBegun() { return g_level; }
void LevelBegan() {
    static int64_t last = kNever;  // a save loaded from the menu begins its level twice
    const bool same = NowMs() - last < 3000;
    last = NowMs();
    if (!same) {
        const char* const before = std::getenv("SC_LEVELS_BEGUN");
        g_level = (before ? std::atoi(before) : 0) + 1;
#ifdef _WIN32
        _putenv_s("SC_LEVELS_BEGUN", std::to_string(g_level).c_str());
#endif
        if (std::any_of(g_script.begin(), g_script.end(), [](const Step& s) { return s.level > 0; })) g_start = std::chrono::steady_clock::now();
    }
    if (g_start == std::chrono::steady_clock::time_point::max()) g_start = std::chrono::steady_clock::now();
}

int TakeWheel() { return WheelClaimed() ? 0 : std::exchange(g_list_wheel, 0); }
int ClaimWheel(WheelFor who, bool on) {
    const unsigned mine = 1u << int(who), before = g_wheel_claims;
    g_wheel_claims = on ? before | mine : before & ~mine;
    if (!on || !WheelClaimed()) return 0;
    const int notches = std::exchange(g_list_wheel, 0);
    return before & mine ? notches : 0;
}
int TakeKeypad() { return std::exchange(g_keypad, -1); }

bool TakeAction(int target) {
    constexpr int64_t kOld = 250;
    if (target < 0 || target >= bindings::kTargets) return false;
    return NowMs() - std::exchange(g_own[target].pressed_ms, kNever) < kOld;
}

bool ActionHeld(int target) { return target >= 0 && target < bindings::kTargets && g_own[target].held; }

void SetWalkingSpeed(int step) { g_speed = std::clamp(step, 1, int(std::size(kSpeeds))) - 1; }

int TakeTyped() {
    if (g_typed.empty()) return 0;
    const int c = g_typed[0];
    g_typed.erase(0, 1);
    return c;
}

bool TakeClick() {
    constexpr int64_t kOld = 1000;  // made in a movie or a load
    return NowMs() - g_click_ms.exchange(kNever) < kOld;
}

bool Cursor(int& x, int& y, int& w, int& h) {
    if (app::panel::IsOpen()) return false;  // it is the panel's
    if (!mouse::Cursor(x, y, w, h, g_cursor_set)) return false;
    if (g_cursor_set) x = g_cursor_x, y = g_cursor_y;
    return true;
}

bool KeyboardLast() { return g_keyboard_ms > g_pad_ms || (g_pad_ms == kNever && !g_pad_there); }

bool KeyDown(int vk) {
    constexpr int64_t kNotchMs = 120;
    if (vk == bindings::kWheelUp || vk == bindings::kWheelDown) return NowMs() - g_notch_ms[vk == bindings::kWheelDown] < kNotchMs;
    return g_script_key[vk & 0xFF] || HardwareKey(vk);
}

void MouseUsed() { g_keyboard_ms = NowMs(); }

void Wheel(float notches) {
    static float rest = 0;  // a fine wheel gives parts of a notch; the window's thread, or the script's
    rest += notches;
    const int whole = int(rest);
    if (!whole) return;
    rest -= float(whole);
    g_notch_ms[whole < 0] = NowMs();
    g_notches += whole;
    MouseUsed();
}

void LeftButton(bool down) {
    if (!down && g_click_began.exchange(false)) g_click_ms = NowMs();
    if (down) g_click_began = !app::panel::IsOpen() && (CurrentView() == View::Menu || CurrentView() == View::Typing);
}

}  // namespace controls

// ---- The pad

static void ReadPad(int port, input::Pad& p) {
    if (port != 0) {
        if (app::panel::Steer(port, p)) p = input::Pad{.connected = p.connected};
        return;
    }
    if (!g_script_loaded) LoadScript();
    g_pad_there = p.connected;
    if (!g_script.empty()) RunScript(p);
    NotePad(p);

    // the keyboard is always a controller in port 0, so the game finds a pad on a PC without one
    p.connected = true;
    // the settings have the controller and the keyboard: the game sees an idle pad
    if (app::panel::Steer(port, p)) p = input::Pad{.connected = true};
    else Layout(p);
    if (app::panel::IsOpen()) {
        std::fill(std::begin(g_mode), std::end(g_mode), kNotTheGames);
        g_notches = 0;
        g_click_ms = kNever;
        std::fill(std::begin(g_own), std::end(g_own), Own{});
        return;
    }
    Keyboard(p);
    LayoutHeld();
}

void ScPadInput(int port, input::Pad& p) {
    ReadPad(port, p);
}
