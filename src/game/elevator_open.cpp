// The panel of a lift starts on OPEN each time it is used, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EElevatorPanel.uc,
// s_Use.BeginState). It stayed on the button that was pressed last, so A sent the lift off again.
#include "gadgets.h"

namespace {

using namespace gadgets;

Hook g_use{"EElevatorPanel.s_Use.BeginState", [](Frame& f) {
    if (Get<bool>(f.self, "Interaction.InteractionController.bIsPlayer")) Set(f.self, "SelectedButton", 0);
    f.Original();
}};

}  // namespace
