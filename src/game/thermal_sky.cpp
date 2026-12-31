// The sky in thermal vision. The openings in a level through which its sky is seen are surfaces of their own; in thermal vision
// the engine does not look for the sky behind them and drew them as walls, which hid the buildings that stand beyond. Now they
// stay empty.
//
// From Enhanced SC (MIT, (c) 2026 Joshhhuaaa; src/fixes/thermal_backdrop.cpp).
#include <cstdint>
#include <utility>
#include <vector>

#include "kernel/kernel.h"

using namespace kernel;

namespace {
constexpr uint32_t kThermal = 10, kFakeBackdrop = 0x80;
constexpr uint32_t kNodes = 0x5C, kSurfaces = 0x9C;  // of the level's model
constexpr uint32_t kNodeSize = 0x68, kSurface = 0x1C, kNext = 0x28, kSurfaceSize = 0x30, kFlags = 0x04;
constexpr uint32_t kViewport = 0x04, kViewActor = 0x34, kRendMap = 0x3E0;
}  // namespace

// Draws a node of the level and those in the same plane, 0xBCAF0 (the drawing: its scene is first, its model at 0xC; the node)
X86_EXTERN_FUNC(__imp__sub_000BCAF0);
X86_FUNC(sub_000BCAF0) {
    const uint32_t drawing = R32(ctx.esp + 4), scene = R32(drawing);
    const uint32_t viewport = scene ? R32(scene + kViewport) : 0, viewer = viewport ? R32(viewport + kViewActor) : 0;
    if (!viewer || R32(viewer + kRendMap) != kThermal) return __imp__sub_000BCAF0(ctx, base);

    const uint32_t model = R32(drawing + 0xC), nodes = R32(model + kNodes), surfaces = R32(model + kSurfaces);
    const auto next = [&](uint32_t node) { return nodes + node * kNodeSize + kNext; };
    const auto open = [&](uint32_t node) {
        return node != ~0u && R32(surfaces + R32(nodes + node * kNodeSize + kSurface) * kSurfaceSize + kFlags) & kFakeBackdrop;
    };
    uint32_t first = R32(ctx.esp + 8);
    while (open(first)) first = R32(next(first));
    if (first == ~0u) return Return(ctx, ctx.eax, 0);
    W32(ctx.esp + 8, first);
    // those behind the first are taken out of the chain while the engine goes along it
    std::vector<std::pair<uint32_t, uint32_t>> cut;  // the place of a link, what it was
    for (uint32_t node = first; node != ~0u; node = R32(next(node))) {
        const uint32_t was = R32(next(node));
        uint32_t to = was;
        while (open(to)) to = R32(next(to));
        if (to == was) continue;
        cut.emplace_back(next(node), was);
        W32(next(node), to);
    }
    __imp__sub_000BCAF0(ctx, base);
    for (const auto& [at, was] : cut) W32(at, was);
}
