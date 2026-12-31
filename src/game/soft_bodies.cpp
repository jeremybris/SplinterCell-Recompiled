// Cloth, flags and curtains move as on the console. The engine works them out once a frame from where each corner was the frame
// before, so their weight and stiffness change with the frame rate. Here they go in steps of a thirtieth of a second, the
// console's, and what is seen lies between the last two steps, so that they still move smoothly at 60.
//
// After Enhanced SC (MIT, (c) 2026 Joshhhuaaa; src/fixes/softbody_tick.cpp).
#include <algorithm>
#include <cstring>
#include <unordered_map>
#include <vector>

#include "kernel/kernel.h"
#include "menu.h"
#include "script.h"

using namespace kernel;

namespace {

// AActor, ESoftBodyActor, LevelInfo
constexpr uint32_t kLevel = 0x5C, kLocation = 0xC4, kRotation = 0xD0, kSoftBody = 0x288, kTime = 0x394, kFrameTime = 0x52C;
// UESoftBody
constexpr uint32_t kLastRotation = 0x7C, kLastLocation = 0x88, kCorners = 0x94, kCount = 0x98, kLastDrawn = 0x150, kSmoothTime = 0x158;
constexpr uint32_t kUpdateBuffers = 0x78, kTick = 0x88, kUpdateAttached = 0xBC, kUpdateBounds = 0xC0;  // virtual functions
// a corner
constexpr uint32_t kSize = 0x48, kPlace = 0x04, kBefore = 0x10, kPush = 0x34;
constexpr uint32_t kActorTick = 0x8DF90;
constexpr uint32_t kFadeOut = 0x2B32E8;  // seconds since it was drawn after which one rests

constexpr float kStep = 1.0f / 30.0f;
constexpr int kMostSteps = 4;

struct Body {
    std::vector<float> back, front;  // at the last step but one, at the last
    uint64_t frame = 0;              // it was last worked out in; another may have come into its place since
};
std::unordered_map<uint32_t, Body> g_bodies;
float g_waited = 0;  // since the last step
int g_steps = 0;     // of this frame
uint64_t g_frame_number = 1;

script::OnLevel g_level{[](bool) {
    g_bodies.clear();
    g_waited = 0;
}};
script::Tick g_frame{[](const script::Moment& m) {
    ++g_frame_number;
    g_waited += std::min(m.seconds, 0.2f);
    g_steps = int(g_waited / kStep);
    g_waited -= float(g_steps) * kStep;
    g_steps = std::min(g_steps, kMostSteps);
}};

void SetFloat(uint32_t at, float v) { std::memcpy(HostPtr(at), &v, 4); }

void Keep(uint32_t corners, int n, std::vector<float>& to) {
    to.resize(size_t(n) * 3);
    for (int i = 0; i < n; ++i) std::memcpy(&to[size_t(i) * 3], HostPtr(corners + uint32_t(i) * kSize + kPlace), 12);
}

void Put(uint32_t corners, const Body& b, float part) {
    for (size_t i = 0; i < b.front.size() / 3; ++i)
        for (size_t k = 0; k < 3; ++k) {
            const float from = b.back[i * 3 + k], to = b.front[i * 3 + k];
            SetFloat(corners + uint32_t(i) * kSize + kPlace + uint32_t(k) * 4, part >= 1.0f ? to : from + (to - from) * part);
        }
}

void Step(X86Context& ctx, uint32_t level, uint32_t body) {
    const float now = GF(level + kFrameTime);
    SetFloat(level + kFrameTime, kStep);
    SetFloat(body + kSmoothTime, kStep);
    menu_ui::Virtual(ctx, body, kTick, {});
    SetFloat(level + kFrameTime, now);
}

// one that was not seen for a while would jump by all that its actor has moved since
void Rest(uint32_t actor, uint32_t body, uint32_t corners, int n) {
    std::memcpy(HostPtr(body + kLastRotation), HostPtr(actor + kRotation), 12);
    std::memcpy(HostPtr(body + kLastLocation), HostPtr(actor + kLocation), 12);
    for (int i = 0; i < n; ++i) {
        const uint32_t c = corners + uint32_t(i) * kSize;
        std::memcpy(HostPtr(c + kBefore), HostPtr(c + kPlace), 12);
        std::memset(HostPtr(c + kPush), 0, 12);
    }
}

}  // namespace

// ESoftBodyActor::Tick 0x58A50 (this = the actor; seconds, kind; ret 8): the body's, then AActor's
X86_EXTERN_FUNC(__imp__sub_00058A50);
X86_FUNC(sub_00058A50) {
    const uint32_t actor = ctx.ecx, body = R32(actor + kSoftBody), level = R32(actor + kLevel);
    const uint32_t corners = body ? R32(body + kCorners) : 0;
    const int n = body ? int(R32(body + kCount)) : 0;
    if (!corners || n <= 0 || n > 100000 || !level) return __imp__sub_00058A50(ctx, base);
    if (!(GF(level + kTime) < GF(kFadeOut) + GF(body + kLastDrawn))) {  // it rests
        g_bodies.erase(body);
        return __imp__sub_00058A50(ctx, base);
    }
    Body& b = g_bodies[body];
    const bool gap = g_frame_number - b.frame > 1;
    b.frame = g_frame_number;
    if (gap || b.front.size() != size_t(n) * 3) {
        Rest(actor, body, corners, n);
        Keep(corners, n, b.back);
        Step(ctx, level, body);
        Keep(corners, n, b.front);
    } else if (g_steps) {
        Put(corners, b, 1.0f);
        for (int i = 0; i < g_steps; ++i) {
            std::swap(b.back, b.front);
            Step(ctx, level, body);
            Keep(corners, n, b.front);
        }
    }
    Put(corners, b, g_waited / kStep);
    menu_ui::Virtual(ctx, body, kUpdateAttached, {});
    menu_ui::Virtual(ctx, body, kUpdateBounds, {});
    menu_ui::Virtual(ctx, body, kUpdateBuffers, {});
    const uint32_t seconds = R32(ctx.esp + 4), kind = R32(ctx.esp + 8);
    Return(ctx, menu_ui::This(ctx, kActorTick, actor, {seconds, kind}), 2);
}
