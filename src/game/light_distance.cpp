// SHADOW DISTANCE. The lights that cast shadows, and many others, fade and turn off by their distance from the camera
// (TurnOffDistance, 0 = never). A light and its shadow go together in this game, so the setting moves that distance for both.
// After src/game/light_distance.cpp of SCDA-XBERecomp (MIT, (c) 2026 TGP482, Joshhhuaaa), which changes the lights for good; here
// the longer distance stands only while the engine asks, so a save never holds it.
#include <cstring>

#include "common/extras.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

constexpr uint32_t kTurnOffDistance = 0x1EC;  // ALight

template <class F>
void WithDistance(uint32_t light, F&& call) {
    const uint32_t at = R32(light) + kTurnOffDistance;  // the light's actor comes first
    const float distance = GF(at), times = float(extras::ShadowDistance());
    if (times == 1.0f || distance <= 0.0f) return call();
    const float longer = distance * times;
    std::memcpy(HostPtr(at), &longer, 4);
    call();
    std::memcpy(HostPtr(at), &distance, 4);
}

}  // namespace

// Both ask whether a light (esi) is lit in this view and fade it, and keep the answer in the light until the next view:
// 0xBBB90 for beams and what is seen, 0xBBD90 for the level's and the actors' own lights.
X86_EXTERN_FUNC(__imp__sub_000BBB90);
X86_FUNC(sub_000BBB90) {
    WithDistance(ctx.esi, [&] { __imp__sub_000BBB90(ctx, base); });
}

X86_EXTERN_FUNC(__imp__sub_000BBD90);
X86_FUNC(sub_000BBD90) {
    WithDistance(ctx.esi, [&] { __imp__sub_000BBD90(ctx, base); });
}
