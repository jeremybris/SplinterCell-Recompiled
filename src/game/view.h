#pragma once
#include <cstdint>
#include <cstring>

// A view being drawn, the engine's FSceneNode, in the game's memory
namespace view {

template <class T = uint32_t>
T Read(const uint8_t* base, uint32_t p) {
    T v;
    std::memcpy(&v, base + p, sizeof(v));
    return v;
}

constexpr uint32_t kViewport = 0x04, kParent = 0x08, kProjection = 0x8C;
constexpr uint32_t kNightVision = 0x1CC, kThermal = 0x1D0;
constexpr uint32_t kViewportActor = 0x34, kActorRendMap = 0x3E0;
constexpr uint32_t kRendMapLit = 5;

// the player's own view in normal light: not the sky's, a light's, night vision's or thermal vision's
inline bool Plain(const uint8_t* base, uint32_t node) {
    if (!node || Read(base, node + kParent)) return false;
    if (Read(base, node + kNightVision) == 1 || Read(base, node + kThermal) == 1) return false;
    const uint32_t viewport = Read(base, node + kViewport);
    const uint32_t actor = viewport ? Read(base, viewport + kViewportActor) : 0;
    return actor && Read(base, actor + kActorRendMap) == kRendMapLit;
}

// the distance fog of the view that began last, which the render interface has for its sky by the time it is needed
struct Fog {
    uint32_t enabled = 0;
    float start = 0, end = 0;
};
inline Fog g_fog;

}  // namespace view
