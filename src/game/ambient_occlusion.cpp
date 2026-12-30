// Ambient occlusion: where in a frame it goes. The renderer's side is src/common/render_occlusion.cpp; after
// SCDA-XBERecomp's src/versus/ambient_occlusion.cpp (MIT, (c) 2026 TGP482, Joshhhuaaa), at this game's addresses.
#include <cstring>

#include "common/extras.h"
#include "common/render_extras.h"
#include "game/view.h"
#include "xdk/d3d8.h"
#include "xdk/hle.h"

namespace {

using view::Read;

constexpr uint32_t kFogEnabled = 0x3EC, kFogStart = 0x3F0, kFogEnd = 0x3F4;  // in the render interface

void PostOcclusion(const uint8_t* base, uint32_t node, uint32_t ri) {
    float m[16];
    std::memcpy(m, base + node + view::kProjection, sizeof(m));
    if (m[11] != 1 || m[15] != 0 || !m[0] || !m[5]) return;  // not a perspective one
    extras::OcclusionPost p{1 / m[0], 1 / m[5], m[8], m[9], m[14], m[10], 0, 0, 0};
    const float start = Read<float>(base, ri + kFogStart), end = Read<float>(base, ri + kFogEnd);
    if (Read(base, ri + kFogEnabled) && end > start) {
        p.fog_slope = 1 / (end - start);
        p.fog_offset = -start * p.fog_slope;
        p.fog_amount = 1;
    }
    d3d::Post(extras::kOcclusion, reinterpret_cast<const float*>(&p), sizeof(p) / sizeof(float));
}

}  // namespace

// 0xBDC90 (render info: view, ..., render interface at +4) draws a view's translucent surfaces, after all opaque ones
// and the sky
X86_EXTERN_FUNC(__imp__sub_000BDC90);
X86_FUNC(sub_000BDC90) {
    if (extras::ambient_occlusion) {
        const uint32_t info = Read(base, ctx.esp + 4);
        const uint32_t node = Read(base, info);
        if (view::Plain(base, node)) PostOcclusion(base, node, Read(base, info + 4));
    }
    __imp__sub_000BDC90(ctx, base);
}
