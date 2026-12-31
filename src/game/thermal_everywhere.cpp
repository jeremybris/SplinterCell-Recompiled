// Option: heat vision in every level, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EPlayerController.uc, Possess). The first
// levels take it from Sam by a mark on the place where he starts, which he gives to his goggles.
#include "common/enhanced.h"
#include "gadgets.h"

namespace {

using namespace gadgets;

enhanced::Option g_everywhere{"GADGETS", "thermal_everywhere", "THERMAL VISION IN EVERY LEVEL", false};

Tick g_tick{[](const Moment&) {
    const Ref pc = Player();
    const Ref goggle = pc ? Get<Ref>(pc, "Goggle") : 0;
    if (!goggle) return;
    const Ref start = Get<Ref>(pc, "StartSpot");
    const bool none = !g_everywhere.On() && start && Has(start, "bNoThermalAvailable") && Get<bool>(start, "bNoThermalAvailable");
    if (Get<bool>(goggle, "bNoThermalAvailable") == none) return;
    Set(goggle, "bNoThermalAvailable", none);
    if (none && Get<int>(goggle, "CurrentMode") == 10 && InState(goggle, "GoggleDown")) Call(goggle, "SwitchGoggle", {5});
}};

}  // namespace
