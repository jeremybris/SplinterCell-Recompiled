// The mod's achievements: counted in achievements.cpp, listed after the statistics' page of the pause menu.
#pragma once
#include <cstdint>
#include <string>

struct X86Context;

namespace achievements {

bool On();
int Pages();
std::string Title(const std::string& usual);  // of a page that fills the screen: it says a new achievement for a while, and the notice stays away
void DrawPage(X86Context& ctx, uint32_t canvas, int x, int y, int w, int page);  // in the font that is set

// a dark box with the game's frame: in stats_screen.cpp
void Box(X86Context& ctx, uint32_t menu, uint32_t canvas, int x, int y, int w, int h);

}  // namespace achievements
