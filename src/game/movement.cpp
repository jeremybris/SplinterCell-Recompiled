// CONTROLLER SENSITIVITY, and a walk that is no faster at an angle: two move keys at once push the game's imaginary stick to 1.4
// times its length, which it takes for speed. NORMALISED DIAGONAL MOVEMENT brings it back to 1. STARTING SPEED is the step of the
// walking speed a level begins with.
//
// From Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EPlayerController.uc, GetControllerSensitivity, bNormalizeMovement and
// m_iInitialSpeed; the response of the sensitivity is that of its camera).
#include <bit>
#include <cmath>

#include "common/controls.h"
#include "common/enhanced.h"
#include "script.h"
#include "xdk/hle.h"

namespace {

enhanced::Option g_sensitivity{"CONTROLS", "controller_sensitivity", "CONTROLLER SENSITIVITY", enhanced::Range{1, 100, 1, ""}, 50};
enhanced::Option g_diagonal{"CONTROLS", "normalize_movement", "NORMALISED DIAGONAL MOVEMENT", true};
enhanced::Option g_speed{"CONTROLS", "starting_speed", "STARTING WALKING SPEED", enhanced::Range{1, 5, 1, ""}, 5};

// 50 is the game's own
float Sensitivity() {
    const float at = 0.5f + float(g_sensitivity.Value() - 1) / 99.0f * 1.5f, middle = 0.5f + 49.0f / 99.0f * 1.5f;
    return std::pow(at / middle, 1.5f);
}

float g_scaled = 1;  // what the player's aTurn and aLookUp have been multiplied by

// the sticks are in the player's variables by now, once a frame; the mouse has a speed of its own
script::Hook g_look{"PlayerInput.PlayerInput", [](script::Frame& f) {
    g_scaled = 1;
    if (g_sensitivity.Value() != 50 && !controls::KeyboardLast()) {
        const script::Ref player = script::OuterOf(f.self);
        g_scaled = Sensitivity();
        for (const char* axis : {"aTurn", "aLookUp"}) script::Set(player, axis, script::Get<float>(player, axis) * g_scaled);
    }
    f.Original();
}};

void Straight(script::Frame& f) {
    if (g_diagonal.On()) {
        const float forward = script::Get<float>(f.self, "aForward"), strafe = script::Get<float>(f.self, "aStrafe");
        if (const float length = std::hypot(forward, strafe); length > 1.0f) {
            script::Set(f.self, "aForward", forward / length);
            script::Set(f.self, "aStrafe", strafe / length);
        }
    }
    f.Original();
}
script::Hook g_moves[] = {{"EPlayerController.s_PlayerWalking.PlayerMove", Straight},
                          {"EPlayerController.s_Targeting.PlayerMove", Straight},
                          {"EPlayerController.s_GrabTargeting.PlayerMove", Straight},
                          {"EPlayerController.s_Throw.PlayerMove", Straight}};

int g_given = 0;
script::OnLevel g_level{[](bool) { g_given = 0; }};
script::Tick g_tick{[](const script::Moment&) {
    if (g_given == g_speed.Value()) return;
    g_given = g_speed.Value();
    controls::SetWalkingSpeed(g_given);
}};

}  // namespace

// The camera behind Sam stops both axes at 1, so that more than the game's own sensitivity would do nothing there with the stick
// at its end. It gets them as they came, and its turning speed is changed instead. 0x13C720 is a function of the EPlayerCam.
X86_EXTERN_FUNC(__imp__sub_0013C720);
X86_FUNC(sub_0013C720) {
    constexpr uint32_t kPlayer = 0x1294, kSpeeds[] = {0x132C, 0x1330}, kAxes[] = {0x3B8, 0x3BC};
    const float by = g_scaled;
    if (by == 1) return __imp__sub_0013C720(ctx, base);
    const uint32_t camera = ctx.ecx, player = kernel::R32(camera + kPlayer);
    auto put = [](uint32_t at, float v) { kernel::W32(at, std::bit_cast<uint32_t>(v)); };
    float axes[2], speeds[2];
    for (int i = 0; i < 2; ++i) {
        put(player + kAxes[i], (axes[i] = GF(player + kAxes[i])) / by);
        put(camera + kSpeeds[i], (speeds[i] = GF(camera + kSpeeds[i])) * by);
    }
    __imp__sub_0013C720(ctx, base);
    for (int i = 0; i < 2; ++i) {
        put(player + kAxes[i], axes[i]);
        put(camera + kSpeeds[i], speeds[i]);
    }
}
