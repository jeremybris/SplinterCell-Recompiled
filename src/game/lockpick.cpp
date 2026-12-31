// Picking locks, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EPickLockSystem.uc, Init; ESwingingDoor.uc, RandomizeLockPattern)
#include <random>

#include "common/enhanced.h"
#include "script.h"

namespace {

using script::Get;
using script::Ref;

enhanced::Option g_random{"GAMEPLAY", "random_locks", "RANDOM LOCK COMBINATIONS", true};
constexpr int kPins = 6, kNoPin = 4;  // else the quadrant that lifts it, 0 to 3

script::Hook g_begin{"EPickLockSystem.Init", [](script::Frame& f) {
    f.Original();
    // drawn close before the camera, it took part in the shadows of the level
    script::Set(f.self, "bDontAffectEchelonLighting", true);

    // the training tells which way to turn
    if (!g_random.On() || script::MapName().starts_with("0_0_")) return;
    const Ref door = Get<Ref>(f.Get<Ref>("plint"), "MyDoor");
    if (!door) return;
    static std::mt19937 dice{std::random_device{}()};
    for (int i = 0; i < kPins; ++i) {
        const std::string pin = "Combinaison[" + std::to_string(i) + "]";
        if (Get<int>(door, pin, kNoPin) != kNoPin) script::Set(door, pin, int(dice() % 4));
    }
}};

}  // namespace
