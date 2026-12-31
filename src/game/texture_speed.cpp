// Animated textures at the pace they had on the console. One without a rate of its own goes on by a picture each time the engine
// asks, which is each frame: twice as fast at 60 as at the console's 30. Here it goes on 30 times a second at most.
//
// After Enhanced SC (MIT, (c) 2026 Joshhhuaaa; src/fixes/texture_tick.cpp).
#include <algorithm>
#include <cstring>

#include "kernel/kernel.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {
constexpr uint32_t kMaxFrameRate = 0xA8, kWaited = 0xAC;  // UTexture; the second is used only by those with a rate
constexpr float kStep = 1.0f / 30.0f;
constexpr float kEarly = 0.002f;  // two frames of 60 make a step even when they come a little early
}  // namespace

// UTexture::Tick 0xEAD20 (this = the texture; seconds; ret 4)
X86_EXTERN_FUNC(__imp__sub_000EAD20);
X86_FUNC(sub_000EAD20) {
    const uint32_t texture = ctx.ecx;
    const float seconds = GF(ctx.esp + 4);
    if (GF(texture + kMaxFrameRate) != 0.0f || !(seconds > 0.0f)) return __imp__sub_000EAD20(ctx, base);
    float waited = GF(texture + kWaited) + seconds;
    const bool due = waited >= kStep - kEarly;
    if (due) waited = std::clamp(waited - kStep, -kEarly, kStep);
    std::memcpy(HostPtr(texture + kWaited), &waited, 4);
    if (due) return __imp__sub_000EAD20(ctx, base);
    Return(ctx, ctx.eax, 1);
}
