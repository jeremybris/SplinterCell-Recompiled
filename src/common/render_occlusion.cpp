// Ambient occlusion from the scene's depth, multiplied into its colour. After SCDA-XBERecomp's backends (MIT, (c) 2026
// TGP482, Joshhhuaaa), as passes of the renderer's hooks.
#include <algorithm>

#include "common/render_hlsl.h"
#include "common/render_passes.h"

namespace extras {

using namespace gpu;

constexpr float kRadius = 80;     // in the world, about a man's waist
constexpr float kMostSpan = 0.15f;  // of the picture's height

struct OcclusionConstants {
    float proj[4], zp[4], vp[4], opt[4], fog[4];
};

void Occlusion::Draw(RenderContext& ctx, const State& s, const OcclusionPost& p, bool gtao) {
    TargetBase* rt = ctx.FindTarget(s.rt, false);
    TargetBase* ds = ctx.FindTarget(s.zs, true);
    uint32_t gw = 0, gh = 0;
    ctx.GuestSize(gw, gh);
    if (!rt || !ds || rt->gw != gw || rt->gh != gh || ds->w != rt->w || ds->h != rt->h) return;

    const Viewport& v = s.viewport;
    const float range = v.max_z - v.min_z;
    const float kx = float(rt->w) / float(gw), ky = float(rt->h) / float(gh);
    const float x = float(v.x) * kx, y = float(v.y) * ky;
    const float w = std::min(float(v.w) * kx, float(rt->w) - x), h = std::min(float(v.h) * ky, float(rt->h) - y);
    if (range <= 0 || w < 1 || h < 1) return;

    Picture* depth = ctx.ReadTarget(*ds);
    Picture* first = pictures_[0].Ensure(ctx, rt->w, rt->h, DXGI_FORMAT_R16G16_FLOAT);
    Picture* second = pictures_[1].Ensure(ctx, rt->w, rt->h, DXGI_FORMAT_R16G16_FLOAT);
    if (!depth || !first || !second) return;

    OcclusionConstants c{
        .proj = {p.unproject_x, p.unproject_y, p.centre_x, p.centre_y},
        .zp = {-p.depth_z * range, 1 - v.min_z - p.depth_1 * range, 0, 0},
        .vp = {x, y, w, h},
        .opt = {kRadius, kMostSpan * h, 0, 0},
        .fog = {p.fog_slope, p.fog_offset, p.fog_amount, rt->range},
    };
    PassInfo pass{.hlsl = kAoHlsl, .ps = gtao ? "gtao" : "occlusion", .in = {depth}, .constants = &c, .bytes = sizeof(c)};
    pass.rect[0] = int32_t(x), pass.rect[1] = int32_t(y);
    pass.rect[2] = int32_t(x + w), pass.rect[3] = int32_t(y + h);
    if (!ctx.RunPass(pass, *first)) return;
    c.opt[2] = 1;
    pass.ps = "occlusion_blur";
    pass.in[0] = nullptr, pass.in[1] = first;
    if (!ctx.RunPass(pass, *second)) return;
    c.opt[2] = 0, c.opt[3] = 1;
    pass.ps = "occlusion_apply";
    pass.in[1] = second, pass.in[2] = ctx.CopyTarget(*rt);
    if (!pass.in[2]) return;
    pass.blend = PassBlend::Multiply;
    ctx.RunPass(pass, *rt);
}

}  // namespace extras
