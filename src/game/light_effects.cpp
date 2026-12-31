// Flickering, blinking and strobe lights at the pace they had on the console. The engine draws the lot anew for every picture:
// a flicker is a new random number and a strobe the other of its two states each time, so at 60 pictures a second they went twice
// as fast as at the console's 30. Here each keeps what it has for a thirtieth of a second.
//
// After Enhanced SC (MIT, (c) 2026 Joshhhuaaa; src/fixes/light_effect_tick.cpp).
#include <cstring>
#include <unordered_map>

#include "kernel/kernel.h"
#include "script.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

constexpr uint32_t kLevel = 0x5C, kLightType = 0x1AC;  // of the actor
constexpr uint32_t kTime = 0x394;                      // of the level
constexpr uint32_t kColor = 0x04, kDrawnColor = 0x4C;  // of the light: 4 numbers, and the first 3 of them again
constexpr uint32_t kStrobeOff = 0x37CC74, kStrobeTime = 0x37CC78;
enum : uint8_t { kBlink = 3, kFlicker = 4, kStrobe = 5 };

struct Held {
    int step = -1;
    uint8_t color[16];
};
std::unordered_map<uint32_t, Held> g_held;  // by the actor

script::OnLevel g_level{[](bool) { g_held.clear(); }};

}  // namespace

// FDynamicLight 0xB1900 (this = the light; actor; ret 4), for each light of each picture
X86_EXTERN_FUNC(__imp__sub_000B1900);
X86_FUNC(sub_000B1900) {
    const uint32_t light = ctx.ecx, actor = R32(ctx.esp + 4);
    const uint8_t type = actor ? *(base + actor + kLightType) : 0;
    const uint32_t level = actor ? R32(actor + kLevel) : 0;
    if (type < kBlink || type > kStrobe || !level) return __imp__sub_000B1900(ctx, base);
    const int step = int(GF(level + kTime) * 30.0f);
    if (type == kStrobe) {
        W32(kStrobeTime, R32(level + kTime));  // so the engine leaves it as it is
        W32(kStrobeOff, uint32_t(step & 1));
        return __imp__sub_000B1900(ctx, base);
    }
    __imp__sub_000B1900(ctx, base);
    Held& h = g_held[actor];
    if (h.step != step) {
        h.step = step;
        std::memcpy(h.color, HostPtr(light + kColor), 16);
    } else {
        std::memcpy(HostPtr(light + kColor), h.color, 16);
        std::memcpy(HostPtr(light + kDrawnColor), h.color, 12);
    }
}
