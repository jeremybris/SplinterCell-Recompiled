// The split jump with a weapon, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EPlayerController.uc, s_SplitTargeting.PlayerMove
// and s_SplitSniping.NotifyReloading)
#include "script.h"

namespace {

using script::Get;
using script::Ref;

constexpr int kWalking = 0, kSplitFirstPerson = 26;  // of the camera

// Sam can let go with the weapon drawn too: by the crouch button, as the jump button is the scope there.
script::Hook g_drop{"EPlayerController.s_RappellingTargeting.PlayerMove", [](script::Frame& f) {
    if (!f.In("s_SplitTargeting") || Get<int>(f.self, "bDuck") <= 0 || Get<bool>(f.self, "bInTransition") ||
        Get<bool>(f.self, "bInGunTransition"))
        return f.Original();
    script::Set(f.self, "bDuck", 0);
    const Ref sam = Get<Ref>(f.self, "EPawn");
    const float radius = Get<float>(sam, "CollisionRadius");
    float height = Get<float>(sam, "CollisionHeight");
    const float curled = height;
    script::Read(script::LookDefault(script::ClassOf(sam), "CollisionHeight"), height);
    // as s_Split does it: down a little if his head has no room above
    if (!script::Call(sam, "FastPointCheck", {Get<script::Vector>(sam, "Location"), script::Vector{radius, radius, height}, true, true, true}).Get<bool>())
        script::Call(sam, "Move", {script::Vector{0, 0, -curled}});
    script::Call(sam, "SetCollisionSize", {radius, height});
    script::Call(Get<Ref>(f.self, "m_camera"), "SetMode", {kWalking});
    script::GotoState(f.self, "s_PlayerJumping");
}};

// Reloading while looking through the scope put the camera where it is on a rope.
script::Hook g_reload{"EPlayerController.s_RappellingSniping.NotifyReloading", [](script::Frame& f) {
    const bool split = f.In("s_SplitSniping");
    f.Original();
    if (split) script::Call(Get<Ref>(f.self, "m_camera"), "SetMode", {kSplitFirstPerson});
}};

}  // namespace
