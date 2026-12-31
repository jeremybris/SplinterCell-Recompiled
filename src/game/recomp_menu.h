#pragma once
#include <cstdint>

struct X86Context;

namespace recomp_menu {

// app::panel::Warning over the game's Settings, last on the page. `menu` is the one that draws the page
void DrawWarning(X86Context& ctx, uint32_t menu, uint32_t canvas);

}  // namespace recomp_menu
