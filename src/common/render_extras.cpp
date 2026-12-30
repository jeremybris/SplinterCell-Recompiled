// The renderer's side of the additions in extras.h. There is one gpu::RenderHooks for the whole program, this one.
#include "common/extras.h"

#include <algorithm>
#include <memory>
#include <string>

#include "gpu/render_hooks.h"
#include "gpu/texture.h"

namespace extras {
namespace {

using namespace gpu;

// The console's shadow map, one shared by every light and drawn again for each: twice as wide as high
constexpr uint32_t kMapWidth = 1024, kMapHeight = 512;

enum : uint32_t { kSoftShadow = 1 };  // PixelVariant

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
        const bool remake = shadows != shadows_;
        shadows_ = shadows;
        return remake;
    }

    bool EditsVertexRegisters() const override { return false; }

    // the colour surface bound with the shadow map has no memory of its own and nothing reads it
    bool TargetKey(const Surface& s, bool depth, uint64_t&) override {
        return !shadows_ || depth || s.data || !IsShadowMap(s);
    }

    void MakeTarget(const Surface&, bool, uint32_t gw, uint32_t gh, float& scale, uint32_t&, DXGI_FORMAT&) override {
        if (shadows_ && gw == kMapWidth && gh == kMapHeight) scale = float(shadows_) / kMapHeight;
    }

    // any thread, some with a state that has only shaders in it
    uint32_t PixelVariant(const State& s) const override {
        return shadow_filter && ReadsShadow(s) ? kSoftShadow : 0;
    }

    std::string Pixel(std::string hlsl, uint32_t variant) const override {
        if (variant & kSoftShadow) Replace(hlsl, Shadow(), SoftShadow());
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

    static void Replace(std::string& text, const std::string& from, const std::string& to) {
        const size_t at = text.find(from);
        if (at != std::string::npos) text.replace(at, from.size(), to);
    }

    uint32_t shadows_ = 0;  // ShadowResolution() as the targets have it
};

}  // namespace

void StartRenderer() { gpu::SetRenderHooks(std::make_unique<Renderer>()); }

}  // namespace extras
