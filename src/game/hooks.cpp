// Hooks for Splinter Cell's default.xbe. A strong definition replaces the recompiled function at that address.
// The game is Unreal Engine 2; its text is UTF-16.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>

#include "app/app.h"
#include "common/mouse.h"
#include "controls.h"
#include "core/host_file.h"
#include "core/log.h"
#include "hud_side.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
#include "xdk/hle.h"

namespace {

uint32_t Arg(X86Context& ctx, uint8_t* base, int i) {
    uint32_t v;
    std::memcpy(&v, base + ctx.esp + 4 + 4 * i, 4);
    return v;
}

std::string Narrow(uint8_t* base, uint32_t p) {
    std::string s;
    for (uint16_t c; p && s.size() < 260; p += 2) {
        std::memcpy(&c, base + p, 2);
        if (!c) break;
        s += c < 128 ? char(c) : '?';
    }
    return s;
}

}  // namespace

bool g_sc_skip_intro = true;    // settings.toml: skip_intro
bool g_sc_hold_to_skip = true;  // settings.toml: hold_to_skip, mission videos

// ---- Starting level --------------------------------------------------------------------------------------------------
// 0x295D0 is the engine's appSprintf (out, format, ...). On a cold boot 0x1F480 writes "MAPNAME=%s " with the first map of
// the disc's list. SC_LEVEL=1_1_0Tbilisi in the environment stands in for that name, for testing; the first call alone,
// so the game's own level changes work as always.
X86_EXTERN_FUNC(__imp__sub_000295D0);
X86_FUNC(sub_000295D0) {
    static bool first = true;
    if (first && Arg(ctx, base, 1) == 0x261E70) {
        first = false;
        if (const char* level = std::getenv("SC_LEVEL"); level && *level && std::strlen(level) < 64) {
            LOGR("starting level %s, not %s (SC_LEVEL)", level, Narrow(base, Arg(ctx, base, 2)).c_str());
            const std::string text = std::string("MAPNAME=") + level + " ";
            const uint32_t out = Arg(ctx, base, 0);
            for (size_t i = 0; i <= text.size(); ++i) {
                const uint16_t c = i < text.size() ? uint16_t(text[i]) : 0;
                std::memcpy(base + out + 2 * i, &c, 2);
            }
            kernel::Return(ctx, uint32_t(text.size()), 0);
            return;
        }
    }
    __imp__sub_000295D0(ctx, base);
}

// ---- Movies ----------------------------------------------------------------------------------------------------------
// 0x13BE0 (viewport, path, skippable, sound tracks, volume; the caller cleans up) plays a movie to its end. If it is
// skippable, as the intro and the missions' movies are, it asks 0x11D50 (this = viewport) after each frame whether to stop.
// That polls the four pads and says yes once A or START is let go. With hold_to_skip a mission's movie goes on after a short
// press of A and stops once A has been down for kHoldToSkip; START works as ever.
constexpr auto kHoldToSkip = std::chrono::milliseconds(1000);
constexpr uint32_t kPads = 0x180, kPadSize = 0x2C, kPadA = 0x1C;  // in the viewport: A as of the last poll, 0 to 255

static bool g_hold_movie = false;  // a movie that a held A skips is playing; game thread
static bool g_a_down = false;
static std::chrono::steady_clock::time_point g_a_since;

X86_EXTERN_FUNC(__imp__sub_00011D50);
X86_FUNC(sub_00011D50) {
    if (!g_hold_movie || !g_sc_hold_to_skip) {
        g_a_down = false;
        __imp__sub_00011D50(ctx, base);
        return;
    }
    const uint32_t a = ctx.ecx + kPads + kPadA;
    for (int i = 0; i < 4; ++i) base[a + i * kPadSize] = 0;  // A was not down, so it cannot be let go
    __imp__sub_00011D50(ctx, base);
    if (ctx.eax) return;  // START
    bool down = false;
    for (int i = 0; i < 4; ++i) down |= base[a + i * kPadSize] >= 0x80;
    const auto now = std::chrono::steady_clock::now();
    if (down && !g_a_down) g_a_since = now;
    g_a_down = down;
    if (down && now - g_a_since >= kHoldToSkip) {
        LOGR("movie skipped, A held");
        ctx.eax = 1;
    }
}

X86_EXTERN_FUNC(__imp__sub_00013BE0);
X86_FUNC(sub_00013BE0) {
    const std::string name = Narrow(base, Arg(ctx, base, 1));
    static const bool none = std::getenv("SC_NO_MOVIES") != nullptr;  // for testing
    auto is = [&](const char* s) { return name.size() >= std::strlen(s) && !_stricmp(name.c_str() + name.size() - std::strlen(s), s); };
    const bool intro = is("logos.bik") || is("videointro.bik");
    const bool skip = none || (g_sc_skip_intro && intro);
    LOGR("movie %s%s", name.c_str(), skip ? " skipped" : "");
    if (skip) {
        kernel::Return(ctx, 0, 0);
        return;
    }
    g_hold_movie = !intro && (Arg(ctx, base, 2) & 0xFF);
    g_a_down = false;  // A held since before the movie counts from its start
    __imp__sub_00013BE0(ctx, base);
    g_hold_movie = false;
    LOGR("movie over");
}

// ---- Mouse look ------------------------------------------------------------------------------------------------------
// UInput::FindAxisName 0x85490 (actor, name; ret 8) looks up a player variable such as aTurn in the actor that has the
// controls, and UInput::DirectAxis 0x85A90 (key, value, seconds; ret 12) stores a stick's value there once a frame. The
// camera script puts that through a response curve and a turning speed, both meant for a stick, so the mouse's turn goes
// straight into the actor's Rotation instead, which the script goes on from. The optic cable and the thrown cameras have a
// rotation of their own, which they turn by aTurn and aLookUp as they stand: there the mouse is added to those two.
constexpr uint32_t kKeyTurn = 0xE2, kKeyLookUp = 0xE9;             // IK_JoyZ and the other axis after it, once a frame
constexpr uint32_t kTurnVariable = 0x01557BB8 - 0x015578D0;        // from Rotation to aTurn
constexpr uint32_t kRotation = 0xD0;                               // in the actor
constexpr int kMaxPitch = 16380;                                   // EPlayerCam's m_maxPitch
constexpr float kUnitsPerCount = 0.04f * 65536.0f / 360.0f;        // 65536 = a full turn

static uint32_t g_axis = 0;  // the variable the running DirectAxis stores to

X86_EXTERN_FUNC(__imp__sub_00085490);
X86_FUNC(sub_00085490) {
    __imp__sub_00085490(ctx, base);
    g_axis = ctx.eax;
}

X86_EXTERN_FUNC(__imp__sub_00085A90);
X86_FUNC(sub_00085A90) {
    const uint32_t key = Arg(ctx, base, 0);
    static float look_up = 0;  // for aLookUp, which comes after aTurn
    g_axis = 0;
    __imp__sub_00085A90(ctx, base);
    if (!g_axis) return;
    auto add = [&](float value) {
        float v;
        std::memcpy(&v, base + g_axis, 4);
        v += value;
        std::memcpy(base + g_axis, &v, 4);
    };
    if (key == kKeyLookUp && look_up != 0) add(std::exchange(look_up, 0.0f));
    if (key != kKeyTurn) return;
    static float x = 0, y = 0;  // what is left over from whole units
    float dx = 0, dy = 0;
    mouse::Looked();
    mouse::Take(dx, dy);
    if (dx == 0 && dy == 0) return;
    const uint32_t player = g_axis - kTurnVariable - kRotation;
    float scale = kUnitsPerCount * float(mouse::sensitivity) / 100.0f;
    // through a scope the picture moves as fast under the mouse as without
    if (const float zoom = game_controls::Zoom(player); zoom < 0.99f) scale *= zoom * float(mouse::scope) / 100.0f;
    else if (game_controls::Aiming(player)) scale *= float(mouse::aim) / 100.0f;
    x += (mouse::invert_x ? -dx : dx) * scale;
    y += (mouse::invert_y ? dy : -dy) * scale * float(mouse::vertical) / 100.0f;
    if (const float damping = game_controls::CameraDamping(player); damping != 0) {
        add(std::exchange(x, 0.0f) / damping);
        look_up = -std::exchange(y, 0.0f) / damping;
        return;
    }
    int32_t turn[2];  // pitch, yaw
    std::memcpy(turn, base + g_axis - kTurnVariable, 8);
    const int yaw = int(x), pitch = int(y);
    x -= float(yaw);
    y -= float(pitch);
    turn[0] = std::clamp(int(int16_t(turn[0])) + pitch, -kMaxPitch, kMaxPitch);
    turn[1] += yaw;
    std::memcpy(base + g_axis - kTurnVariable, turn, 8);
}

// ---- Widescreen ------------------------------------------------------------------------------------------------------
// The game only knows 4:3. FSceneNode's setup 0xB0F20 makes a view's shape with FPerspectiveMatrix 0xAE3A0 (this = the
// matrix; half field of view, width, height, near, far; ret 20) or, by a switch, D3DXMatrixPerspectiveFovLH 0x200901
// (matrix, field of view upwards, aspect, near, far; ret 20), both with the aspect at 0x2C5088. The engine leaves out
// what lies outside of the view by the same matrix, so a wider matrix is all it takes. The height seen stays the same.
constexpr uint32_t kViewAspect = 0x2C5088;
constexpr float kWiden = (16.0f / 9.0f) / (4.0f / 3.0f);
static std::atomic<int64_t> g_view_at{-1};  // when the last view of a level was set up

static bool WideFrame() {  // any thread: menus and movies keep the shape they are drawn for
    constexpr int64_t kLinger = 250'000'000;
    const int64_t at = g_view_at;
    return app::Widescreen() && at >= 0 && kernel::GuestNs() - at < kLinger;
}
bool ScWideFrame() { return WideFrame(); }
float ScFrameAspect() { return WideFrame() ? 16.0f / 9.0f : 4.0f / 3.0f; }

static void Widen(uint8_t* base, uint32_t matrix) {
    g_view_at = kernel::GuestNs();
    hud::side = hud::Side::Middle;  // a script may have broken off while it drew the last one's HUD
    if (!app::Widescreen()) return;
    float x;
    std::memcpy(&x, base + matrix, 4);
    x /= kWiden;
    std::memcpy(base + matrix, &x, 4);
}

X86_EXTERN_FUNC(__imp__sub_00200901);
X86_FUNC(sub_00200901) {
    const uint32_t matrix = Arg(ctx, base, 0), aspect = Arg(ctx, base, 2);
    __imp__sub_00200901(ctx, base);
    if (std::memcmp(&aspect, base + kViewAspect, 4) == 0) Widen(base, matrix);
}

X86_EXTERN_FUNC(__imp__sub_000AE3A0);
X86_FUNC(sub_000AE3A0) {  // called for scene views alone
    const uint32_t matrix = ctx.ecx, w = Arg(ctx, base, 1);
    __imp__sub_000AE3A0(ctx, base);
    float width;
    std::memcpy(&width, &w, 4);
    if (width == 640.0f) Widen(base, matrix);  // not the square views of shadows and lights
}

// The HUD, the pause menu and all text: FCanvasUtil::DrawTile 0xB9310 (this = the batch, its canvas's width at +0x18; X1, Y1,
// X2, Y2 in pixels, U1, V1, U2, V2 in texels, Z, material, colour; ret 44). Over a wide view each tile is squeezed towards the
// middle, or towards the side its part of the HUD belongs to (hud_side.cpp), and the wider picture gives it its shape back. One as
// wide as the screen, a fade, a goggles' picture or the band that slides away after a mission, is left alone and still covers it
// all. One in the middle that starts at an edge of the screen, a piece of a scope's mask or of a menu's black border, is carried on
// to the edge with a column of its picture from there.
X86_EXTERN_FUNC(__imp__sub_000B9310);
X86_FUNC(sub_000B9310) {
    constexpr int kArgs = 11, kX1 = 0, kX2 = 2, kU1 = 4, kU2 = 6;
    constexpr float kWidth = 640.0f, kEdge = 1.0f;
    const uint32_t batch = ctx.ecx;
    int32_t width;
    std::memcpy(&width, base + batch + 0x18, 4);
    float tile[kArgs];  // the last two are no floats, only carried along
    std::memcpy(tile, base + ctx.esp + 4, sizeof(tile));
    const float x1 = tile[kX1], x2 = tile[kX2];
    if (width != int32_t(kWidth) || x2 - x1 >= kWidth - 2 * kEdge || !WideFrame()) {  // or drawn into a texture
        __imp__sub_000B9310(ctx, base);
        return;
    }
    const hud::Side side = hud::side;
    const float still = side == hud::Side::Left ? 0 : side == hud::Side::Right ? kWidth : kWidth / 2;
    auto squeezed = [still](float x) { return still + (x - still) / kWiden; };
    tile[kX1] = squeezed(x1);
    tile[kX2] = squeezed(x2);
    // the frames of the HUD's boxes, 8 across at most, meet the edge too when the player's screen position puts them there
    constexpr float kFrame = 12.0f;
    const bool wide = side == hud::Side::Middle && x2 - x1 > kFrame;
    const bool left = wide && std::fabs(x1) <= kEdge, right = wide && std::fabs(x2 - kWidth) <= kEdge;
    float strip[kArgs];
    if (left || right) {
        // cut a little inside: the outermost columns of a scope's mask hold some of its neighbour in the texture
        constexpr float kCut = 4.5f;
        const float texels = tile[kU2] - tile[kU1];
        const float part = std::min(0.5f, kCut / std::max(std::fabs(texels), kCut));
        const float dx = (tile[kX2] - tile[kX1]) * part, du = texels * part;
        std::memcpy(strip, tile, sizeof(strip));
        if (left) {
            tile[kX1] += dx, tile[kU1] += du;
            strip[kX1] = 0, strip[kX2] = tile[kX1], strip[kU1] = strip[kU2] = tile[kU1];
        } else {
            tile[kX2] -= dx, tile[kU2] -= du;
            strip[kX1] = tile[kX2], strip[kX2] = kWidth, strip[kU1] = strip[kU2] = tile[kU2];
        }
    }
    std::memcpy(base + ctx.esp + 4, tile, sizeof(tile));
    __imp__sub_000B9310(ctx, base);
    if (!left && !right) return;
    ctx.esp -= sizeof(strip) + 4;
    std::memcpy(base + ctx.esp + 4, strip, sizeof(strip));
    ctx.ecx = batch;
    __imp__sub_000B9310(ctx, base);
}

// A film in a menu, as the inventory shows of each gadget: UCanvas's VideoPlay ends up in 0xF6210 (canvas, ?; ret 8), which
// decodes a frame and draws it with a rectangle of its own.
extern float d3d8_up_narrow;  // sdk/runtime/xdk/d3d8.cpp: divides the distance from the middle in DrawVerticesUP
X86_EXTERN_FUNC(__imp__sub_000F6210);
X86_FUNC(sub_000F6210) {
    d3d8_up_narrow = WideFrame() ? kWiden : 1.0f;
    __imp__sub_000F6210(ctx, base);
    d3d8_up_narrow = 1.0f;
}
