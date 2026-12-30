// Field of view, in normal play only: scopes, cameras, gadget views and cutscenes keep the game's angle. The models held up in
// front of the camera (lock, keypad, lift buttons) stay the size they were while the scene behind them widens.
// After src/game/fov.cpp of SCDA-XBERecomp (MIT, (c) 2026 TGP482, Joshhhuaaa), with this game's own addresses and tests.
#include <cmath>
#include <cstring>

#include "common/extras.h"
#include "kernel/kernel.h"
#include "xdk/d3d8.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

// UViewport
constexpr uint32_t kController = 0x34;
// EPlayerController
constexpr uint32_t kDesiredFov = 0x3F4, kLockedCamera = 0x5B8, kInCinematic = 0x5E0;  // bit 0 of both
constexpr uint32_t kCameras = 0x5F0, kCameraCount = 0x5F4;  // who asked for a view of its own, the last one has it
constexpr uint32_t kCameraSize = 16, kCameraFov = 8;        // owner, priority, angle, render mode
// AActor
constexpr uint32_t kActorFlags = 0x280, kRenderAtEndOfFrame = 0x10000;  // a held-up model, drawn over everything else

uint32_t g_view = 0;   // the scene node of the frame's view
float g_scale = 1.0f;  // what it was widened by

// Nothing but the player looks: no gadget or cutscene has the camera, and no scope has narrowed the player's own
bool NormalView(uint32_t pc) {
    if (!pc || (R32(pc + kInCinematic) & 1) || (R32(pc + kLockedCamera) & 1)) return false;
    const uint32_t n = R32(pc + kCameraCount);
    if (n == 0 || n >= 64) return false;
    const uint32_t camera = R32(pc + kCameras) + (n - 1) * kCameraSize;
    return R32(camera) == pc && GF(camera + kCameraFov) == GF(pc + kDesiredFov);
}

}  // namespace

// FCameraSceneNode 0xB2380 (this = the node; viewport, actor, location, rotation, angle in degrees; ret 36). The engine leaves
// out what lies outside of the view by the node's own matrices.
X86_EXTERN_FUNC(__imp__sub_000B2380);
X86_FUNC(sub_000B2380) {
    constexpr float kHalf = 3.14159265f / 360.0f;
    const uint32_t from = R32(ctx.esp), node = ctx.ecx;
    const bool frame = from == 0x802BB || from == 0x8057D;
    const bool project = from == 0x864E0 || from == 0x866C0;  // Interaction's WorldToScreen and ScreenToWorld
    float scale = 1.0f;                                       // the others are a Canvas's DrawPortal and DrawActor
    if ((frame || project) && NormalView(R32(R32(ctx.esp + 4) + kController))) scale = extras::FovScale();
    if (scale != 1.0f) {
        const float fov = std::atan(std::tan(GF(ctx.esp + 0x24) * kHalf) * scale) / kHalf;
        std::memcpy(HostPtr(ctx.esp + 0x24), &fov, 4);
    }
    if (frame) {
        g_view = node;
        g_scale = scale;
    } else if (node == g_view) {  // nodes live on the stack
        g_view = 0;
    }
    __imp__sub_000B2380(ctx, base);
}

// FDynamicActor::Render 0xAF7E0 (this = the actor's render data, its actor first; scene node, ...; ret 32), once for each pass
// and for each attached part. Shadow maps have a node of their own.
X86_EXTERN_FUNC(__imp__sub_000AF7E0);
X86_FUNC(sub_000AF7E0) {
    static bool held = false;  // within one, whose parts go with it
    const uint32_t actor = R32(ctx.ecx), node = R32(ctx.esp + 4);
    if (held || g_scale == 1.0f || node != g_view || !actor || !(R32(actor + kActorFlags) & kRenderAtEndOfFrame)) {
        __imp__sub_000AF7E0(ctx, base);
        return;
    }
    held = true;
    d3d::ViewScale(g_scale);
    __imp__sub_000AF7E0(ctx, base);
    d3d::ViewScale(1.0f);
    held = false;
}
