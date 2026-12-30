#pragma once
#include <cstdint>

#include "common/render_extras.h"
#include "gpu/render_hooks.h"

namespace extras {

// a picture kept at a size, made again when that changes; Reset forgets it, the renderer having let it go itself
class KeptPicture {
public:
    gpu::Picture* Ensure(gpu::RenderContext& ctx, uint32_t w, uint32_t h, DXGI_FORMAT fmt) {
        if (picture_ && (picture_->w != w || picture_->h != h)) {
            ctx.ReleasePicture(picture_);
            picture_ = nullptr;
        }
        if (!picture_) picture_ = ctx.MakePicture(w, h, fmt);
        return picture_;
    }
    void Reset() { picture_ = nullptr; }

private:
    gpu::Picture* picture_ = nullptr;
};

class Occlusion {
public:
    void Reset() { pictures_[0].Reset(), pictures_[1].Reset(); }
    void Draw(gpu::RenderContext& ctx, const gpu::State& s, const OcclusionPost& p, bool gtao);

private:
    KeptPicture pictures_[2];
};

// Shader model 3.0: the view's colour held in 16 bits a channel over kHeadroom, so that light adds up past white, until
// Resolve brings it back
class BrightLight {
public:
    static constexpr DXGI_FORMAT kFormat = DXGI_FORMAT_R16G16B16A16_UNORM;
    static constexpr float kHeadroom = 8;

    void Reset();
    void Begin() { waiting_ = true; }  // at the next draw into the view
    // a draw's targets; true when it drew over them
    bool Bound(gpu::RenderContext& ctx, const gpu::State& s, gpu::TargetBase* rt, const gpu::TargetBase* ds);
    void End(gpu::RenderContext& ctx);
    void Resolve(gpu::RenderContext& ctx, gpu::TargetBase& t);

private:
    bool waiting_ = false;
    bool lit_ = false;     // scene_ is held over kHeadroom
    gpu::Surface scene_;
    // near and far glow, each with the picture its blur goes through
    KeptPicture near_[2], far_[2];
};

}  // namespace extras
