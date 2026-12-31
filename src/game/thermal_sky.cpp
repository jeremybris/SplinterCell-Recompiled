// The sky in thermal vision. The openings in a level through which its sky is seen are surfaces of their own; in thermal vision
// the engine does not look for the sky behind them and drew them as walls, which hid the buildings that stand beyond. Now they
// stay empty.
//
// From Enhanced SC (MIT, (c) 2026 Joshhhuaaa; src/fixes/thermal_backdrop.cpp).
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
    if (viewer && R32(viewer + kRendMap) == kThermal) {
        const uint32_t model = R32(drawing + 0xC), nodes = R32(model + kNodes), surfaces = R32(model + kSurfaces);
        uint32_t node = R32(ctx.esp + 8);
        while (node != ~0u && R32(surfaces + R32(nodes + node * kNodeSize + kSurface) * kSurfaceSize + kFlags) & kFakeBackdrop)
            node = R32(nodes + node * kNodeSize + kNext);
        if (node == ~0u) return Return(ctx, ctx.eax, 0);
        W32(ctx.esp + 8, node);
    }
    __imp__sub_000BCAF0(ctx, base);
}
