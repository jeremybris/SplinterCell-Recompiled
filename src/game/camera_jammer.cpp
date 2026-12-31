// Option: while the camera jammer has a camera, Sam's aim stays on it, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa;
// EPlayerController.uc, s_CameraJammerTargeting; ECameraJammer.uc, s_Jamming.Tick).
#include "common/enhanced.h"
#include "gadgets.h"

namespace {

using namespace gadgets;

enhanced::Option g_lock{"GADGETS", "camera_jammer_lock", "CAMERA JAMMER LOCKS ON", false};

Ref Jammed(Frame& f) {
    if (!g_lock.On() || !f.In("s_CameraJammerTargeting")) return 0;
    const Ref item = Get<Ref>(f.self, "EPawn.HandItem");
    return item && Has(item, "JammedCamera") ? Get<Ref>(item, "JammedCamera") : 0;
}

Hook g_look{"EPlayerController.UpdateCameraRotation", [](Frame& f) {
    if (const Ref camera = Jammed(f)) {
        const Vector to = Get<Vector>(camera, "Location"), from = Get<Vector>(f.self, "Location");
        Call(f.self, "SetRotation", {Direction({to.x - from.x, to.y - from.y, to.z - from.z})});
    }
    f.Original();
}};

Hook g_turn{"EPlayerController.s_Targeting.ReduceCameraSpeed", [](Frame& f) {
    f.Original();
    if (Jammed(f)) f.Set("turnMul", 0.0f);
}};

}  // namespace
