// Ambient occlusion: where in a frame it goes. The renderer's side is src/common/render_occlusion.cpp; after
// SCDA-XBERecomp's src/versus/ambient_occlusion.cpp (MIT, (c) 2026 TGP482, Joshhhuaaa), at this game's addresses.
#include <cstring>

#include "common/extras.h"
#include "common/render_extras.h"
#include "game/view.h"
#include "xdk/d3d8.h"
#include "xdk/hle.h"

namespace {

void PostOcclusion(const uint8_t* base, uint32_t node) {
    float m[16];
    std::memcpy(m, base + node + view::kProjection, sizeof(m));
    if (m[11] != 1 || m[15] != 0 || !m[0] || !m[5]) return;  // not a perspective one
    extras::OcclusionPost p{1 / m[0], 1 / m[5], m[8], m[9], m[14], m[10], 0, 0, 0};
    if (const view::Fog& fog = view::g_fog; fog.enabled && fog.end > fog.start) {
        p.fog_slope = 1 / (fog.end - fog.start);
        p.fog_offset = -fog.start * p.fog_slope;
        p.fog_amount = 1;
    }
    d3d::Post(extras::kOcclusion, reinterpret_cast<const float*>(&p), sizeof(p) / sizeof(float));
}

}  // namespace

// 0xBDC90 (render info, whose first word is the view) draws a view's translucent surfaces, after all opaque ones
// and the sky
X86_EXTERN_FUNC(__imp__sub_000BDC90);
X86_FUNC(sub_000BDC90) {
    if (extras::ambient_occlusion) {
        const uint32_t node = view::Read(base, view::Read(base, ctx.esp + 4));
        if (view::Plain(base, node)) PostOcclusion(base, node);
    }
    __imp__sub_000BDC90(ctx, base);
}
