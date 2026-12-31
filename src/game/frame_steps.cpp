// Two places where the engine counts on the console's 30 steps a second and falls short at 60.
//
// Sam catches a ledge he is about to fall past when his reach comes below it within two frames: at 60 that is half as far, and
// jumps that caught on the console miss. And a guard turns towards where his way will have led him in a moment, by the speed times
// the frame's time: at 60 he looks half as far ahead and turns in jerks. Both get the console's frame time.
//
// After Enhanced SC (MIT, (c) 2026 Joshhhuaaa; src/fixes/ledge_grab_tick.cpp and ai_move_tick.cpp).
#include <cstring>

#include "kernel/kernel.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

constexpr uint32_t kLevel = 0x5C, kFrameTime = 0x52C;  // of an actor; of the level, m_dT

template <class F>
void WithConsoleStep(uint32_t actor, F&& call) {
    const uint32_t level = R32(actor + kLevel);
    const float now = level ? GF(level + kFrameTime) : 0.0f, console = 1.0f / 30.0f;
    if (!(now > 0.0f && now < console)) return call();
    std::memcpy(HostPtr(level + kFrameTime), &console, 4);
    call();
    std::memcpy(HostPtr(level + kFrameTime), &now, 4);
}

}  // namespace

// EPlayerController's look for a ledge to catch 0x142720 (this = the controller; ret 20)
X86_EXTERN_FUNC(__imp__sub_00142720);
X86_FUNC(sub_00142720) {
    WithConsoleStep(ctx.ecx, [&] { __imp__sub_00142720(ctx, base); });
}

// EAIController::TurnSmooth 0x11C4E0 (this = the controller; ret 8)
X86_EXTERN_FUNC(__imp__sub_0011C4E0);
X86_FUNC(sub_0011C4E0) {
    WithConsoleStep(ctx.ecx, [&] { __imp__sub_0011C4E0(ctx, base); });
}
