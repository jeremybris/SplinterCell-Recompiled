// The renderer's side of the additions in extras.h. There is one gpu::RenderHooks for the whole program, this one.
#include "common/extras.h"

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

#include "common/render_extras.h"
#include "common/render_passes.h"
#include "gpu/backend_common.h"
#include "gpu/render_hooks.h"
#include "gpu/texture.h"

namespace extras {
namespace {

using namespace gpu;

// The console's shadow map, one shared by every light and drawn again for each: twice as wide as high
constexpr uint32_t kMapWidth = 1024, kMapHeight = 512;

// PixelVariant
enum : uint32_t {
    kSoftShadow = 1,
    kScaled = 2,  // colour times ext.x
    kScreen = 4,  // over the picture by its brightest channel, for ONE and INVSRCCOLOR
};

constexpr uint32_t kBlendOne = 1, kBlendInvSrcColor = 0x301, kBlendInvSrcAlpha = 0x303;

// Shadow() for kSoftShadow: 16 taps over a disk, turned from pixel to pixel. Its size is in the console's texels
// whatever the map's, and the same part of the light's picture in the small copies light beams read
std::string SoftShadow() {
    return std::string(R"(static const float2 kMapTexel = 1 / float2(1024, 512);
float4 shadow(Texture2D<float> t, SamplerComparisonState s, float2 uv, float z, int fmt, float2 px, float2 size) {
    float mx = fmt == 2 ? 65535.0 : 16777215.0;
    float r = )") + (g_reversed_depth ? "1 - clamp(z, 0, mx) / mx" : "clamp(z, 0, mx) / mx") + R"(;
    float turn = frac(52.9829189 * frac(dot(floor(px), float2(0.06711056, 0.00583715)))) * 6.2831853;
    float sum = 0;
    for (int i = 0; i < 16; i++) {
        float a = turn + i * 2.3999632;
        float2 at = float2(cos(a), sin(a)) * sqrt((i + 0.5) / 16) * 3;
        sum += t.SampleCmpLevelZero(s, uv + at * kMapTexel, r);
    }
    return (sum / 16).xxxx;
}
)";
}

class Renderer final : public RenderHooks, public ShaderHooks {
public:
    const ShaderHooks* Shaders() const override { return this; }

    bool Settings() override {
        const uint32_t shadows = ShadowResolution();
        const bool bright = shader_model >= 3;
        const bool remake = shadows != shadows_ || bright != bright_;
        shadows_ = shadows;
        bright_ = bright;
        return remake;
    }

    void Reset(RenderContext& ctx) override {
        ctx.GuestSize(guest_w_, guest_h_);
        occlusion_.Reset();
        light_.Reset();
        lit_target_ = false;
    }

    bool EditsVertexRegisters() const override { return false; }

    // the colour surface bound with the shadow map has no memory of its own and nothing reads it
    bool TargetKey(const Surface& s, bool depth, uint64_t&) override {
        return !shadows_ || depth || s.data || !IsShadowMap(s);
    }

    void MakeTarget(const Surface&, bool depth, uint32_t gw, uint32_t gh, float& scale, uint32_t&,
                    DXGI_FORMAT& fmt) override {
        if (shadows_ && gw == kMapWidth && gh == kMapHeight) scale = float(shadows_) / kMapHeight;
        if (bright_ && !depth && gw == guest_w_ && gh == guest_h_) fmt = BrightLight::kFormat;
    }

    void Command(RenderContext& ctx, const State& s, uint32_t id, const float* p, uint32_t n) override {
        if (id == kLightBegins && bright_) light_.Begin();
        if (id == kLightEnds) light_.End(ctx);
        if (id == kOcclusion && n * sizeof(float) == sizeof(OcclusionPost)) {
            OcclusionPost post;
            std::memcpy(&post, p, sizeof(post));
            occlusion_.Draw(ctx, s, post, ambient_occlusion >= 2);
        }
    }

    bool Bound(RenderContext& ctx, const State& s, TargetBase* rt, TargetBase* ds, bool) override {
        const bool drew = light_.Bound(ctx, s, rt, ds);
        lit_target_ = rt && rt->range != 1;
        return drew;
    }

    void Resolve(RenderContext& ctx, TargetBase& t) override { light_.Resolve(ctx, t); }

    void Pipeline(const State& s, PsoKey& k, uint32_t&) override {
        if (!Screens(s)) return;
        k.dst = kBlendInvSrcAlpha;
        k.wmask &= ~8u;  // alpha
    }

    void Constants(float (*)[4], DrawConstants& c, const TargetBase* rt, uint32_t src_blend) override {
        if (!bright_) return;
        // a blend that multiplies the picture, or keeps it alone, takes the source as it is
        const bool added = rt && src_blend && src_blend != gpu::kBlendDestColor;
        c.ext[0] = added ? 1 / rt->range : 1;
        c.ext[1] = added ? rt->range : 1;
    }

    // any thread, but for shaders built ahead the state has only shaders in it
    uint32_t PixelVariant(const State& s) const override {
        uint32_t variant = bright_ ? kScaled : 0;
        if (shadow_filter && ReadsShadow(s)) variant |= kSoftShadow;
        if (s.rt.header && Screens(s)) variant |= kScreen;
        return variant;
    }

    std::string Pixel(std::string hlsl, uint32_t variant) const override {
        if (variant & kSoftShadow) Replace(hlsl, Shadow(), SoftShadow());
        if (variant & kScreen) {
            Replace(hlsl, Output(), Output() + "outc.a = max(outc.r, max(outc.g, outc.b));\n");
        }
        if (variant & kScaled) hlsl = PastWhite(std::move(hlsl));
        return hlsl;
    }

private:
    static bool IsShadowMap(const Surface& s) {
        TextureDesc d;
        return DescribeSurface(s, d) && d.width == kMapWidth && d.height == kMapHeight;
    }

    static bool ReadsShadow(const State& s) {
        for (int i = 0; i < 4; i++) {
            TextureDesc d;
            if (s.textures[size_t(i)] && DescribeStage(s, i, d) && Format(d.format).depth) return true;
        }
        return false;
    }

    // the clamps to white of a pixel shader's colour made clamps to ext.y, 1 outside a view, and the sum scaled by ext.x
    static std::string PastWhite(std::string hlsl) {
        Replace(hlsl, "float4 main(", "float3 lit(float3 c) { return clamp(c, 0, ext.y); }\nfloat4 main(");
        const size_t body = hlsl.find("float4 main(");
        ReplaceAll(hlsl, body, "float3 c3 = saturate(", "float3 c3 = lit(");
        ReplaceAll(hlsl, body, "cur.rgb = saturate(", "cur.rgb = lit(");
        ReplaceAll(hlsl, body, "outc.rgb = saturate(", "outc.rgb = lit(");
        // a combiner's output at twice or four times its product
        ReplaceAll(hlsl, body, "rgb) * 2), -1, 1);", "rgb) * 2), -1, ext.y);");
        ReplaceAll(hlsl, body, "rgb) * 4), -1, 1);", "rgb) * 4), -1, ext.y);");
        Replace(hlsl, "return outc;", "outc.rgb *= ext.x;\nreturn outc;");
        return hlsl;
    }

    static void ReplaceAll(std::string& text, size_t at, const std::string& from, const std::string& to) {
        while ((at = text.find(from, at)) != std::string::npos) {
            text.replace(at, from.size(), to);
            at += to.size();
        }
    }

    static void Replace(std::string& text, const std::string& from, const std::string& to) {
        const size_t at = text.find(from);
        if (at != std::string::npos) text.replace(at, from.size(), to);
    }

    // a draw into light held over a headroom that weighs the picture by its own colour: that colour is scaled for the
    // sum, so the weight goes by the alpha instead
    bool Screens(const State& s) const {
        return lit_target_ && s.simple[kMBlendEnable >> 2] && s.simple[kMSrcBlend >> 2] == kBlendOne &&
               s.simple[kMDestBlend >> 2] == kBlendInvSrcColor;
    }

    uint32_t shadows_ = 0;            // ShadowResolution() as the targets have it
    std::atomic<bool> bright_ = false;  // shader model 3.0, as the targets have it
    bool lit_target_ = false;         // the bound target holds light over a headroom
    uint32_t guest_w_ = 0, guest_h_ = 0;
    Occlusion occlusion_;
    BrightLight light_;
};

}  // namespace

void StartRenderer() { if (std::getenv("SC_NOHOOKS")) return; gpu::SetRenderHooks(std::make_unique<Renderer>()); }

}  // namespace extras
