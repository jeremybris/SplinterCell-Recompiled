// Shader model 3.0: light that adds up past white. The console adds a view's lights in passes that stop at white, then
// multiplies by the texture and doubles; here the sum goes on, and what still passes white at the end glows. After
// SCDA-XBERecomp's HDR rendering (MIT, (c) 2026 TGP482, Joshhhuaaa), brought back before this game's own glow, whose
// lookups are of a picture that stops at white.
#include <algorithm>

#include "common/render_hlsl.h"
#include "common/render_passes.h"

namespace extras {

using namespace gpu;

constexpr float kGlowStart = 0.75f;  // of the brightest channel; below white, which this game's lights seldom pass
constexpr float kGlowNear = 0.3f, kGlowFar = 0.5f;
constexpr uint32_t kNearShrink = 4, kFarShrink = 16;

struct LightConstants {
    float p0[4], p1[4];
};

void BrightLight::Reset() {
    waiting_ = lit_ = false;
    for (KeptPicture* p : {&near_[0], &near_[1], &far_[0], &far_[1]}) p->Reset();
}

bool BrightLight::Bound(RenderContext& ctx, const State& s, TargetBase* rt, const TargetBase* ds) {
    if (!waiting_ || !rt || !ds || rt->fmt != kFormat) return false;
    waiting_ = false;
    Picture* now = ctx.CopyTarget(*rt);
    LightConstants c{.p0 = {kHeadroom, 0, 0, 0}, .p1 = {}};
    if (!now || !ctx.RunPass({.hlsl = kLightHlsl, .ps = "enter", .in = {now}, .constants = &c, .bytes = sizeof(c)}, *rt)) {
        return true;
    }
    rt->range = kHeadroom;
    scene_ = s.rt;
    lit_ = true;
    return true;
}

void BrightLight::End(RenderContext& ctx) {
    waiting_ = false;
    if (!lit_) return;
    if (TargetBase* t = ctx.FindTarget(scene_, false); t && t->range != 1) Resolve(ctx, *t);
    lit_ = false;
}

// in place, by way of through
static bool Blur(RenderContext& ctx, Picture& p, Picture& through) {
    LightConstants c{.p0 = {}, .p1 = {1.0f / float(p.w), 0, 0, 0}};
    if (!ctx.RunPass({.hlsl = kLightHlsl, .ps = "blur", .in = {&p}, .constants = &c, .bytes = sizeof(c)}, through)) {
        return false;
    }
    c.p1[0] = 0, c.p1[1] = 1.0f / float(p.h);
    return ctx.RunPass({.hlsl = kLightHlsl, .ps = "blur", .in = {&through}, .constants = &c, .bytes = sizeof(c)}, p);
}

void BrightLight::Resolve(RenderContext& ctx, TargetBase& t) {
    lit_ = false;
    t.range = 1;
    Picture* scene = ctx.CopyTarget(t);
    if (!scene) return;
    Picture *near_glow[2], *far_glow[2];
    bool glow = true;
    for (int i = 0; i < 2; i++) {
        // sizes that follow the picture's height, so that the glow is as wide at any render scale
        const uint32_t nh = 480 / kNearShrink * 2, fh = 480 / kFarShrink * 2;
        near_glow[i] = near_[i].Ensure(ctx, std::max(nh * t.w / t.h, 1u), nh, DXGI_FORMAT_R16G16B16A16_FLOAT);
        far_glow[i] = far_[i].Ensure(ctx, std::max(fh * t.w / t.h, 1u), fh, DXGI_FORMAT_R16G16B16A16_FLOAT);
        glow = glow && near_glow[i] && far_glow[i];
    }
    LightConstants c{.p0 = {kHeadroom, kGlowStart, 0, 0}, .p1 = {}};
    PassInfo pass{.hlsl = kLightHlsl, .ps = "bright", .in = {scene}, .constants = &c, .bytes = sizeof(c)};
    if (glow) {
        c.p1[0] = 0.25f / float(near_glow[0]->w), c.p1[1] = 0.25f / float(near_glow[0]->h);
        glow = ctx.RunPass(pass, *near_glow[0]) && Blur(ctx, *near_glow[0], *near_glow[1]);
    }
    if (glow) {
        c.p1[0] = 0.25f / float(far_glow[0]->w), c.p1[1] = 0.25f / float(far_glow[0]->h);
        pass.ps = "shrink", pass.in[0] = near_glow[0];
        glow = ctx.RunPass(pass, *far_glow[0]) && Blur(ctx, *far_glow[0], *far_glow[1]) &&
               Blur(ctx, *far_glow[0], *far_glow[1]);
    }
    c.p0[2] = glow ? kGlowNear : 0, c.p0[3] = glow ? kGlowFar : 0;
    pass.ps = "tone";
    pass.in[0] = scene, pass.in[1] = glow ? near_glow[0] : nullptr, pass.in[2] = glow ? far_glow[0] : nullptr;
    ctx.RunPass(pass, t);
}

}  // namespace extras
