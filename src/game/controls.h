#pragma once
#include <cstdint>

struct X86Context;

namespace game_controls {

void Tap(X86Context& ctx, uint32_t viewport, uint32_t key);  // presses and lets go a key, by the engine's number
// The optic cable and the thrown cameras turn by the stick's variables times this, 0 when the player looks through neither
float CameraDamping(uint32_t player);
float Zoom(uint32_t player);    // how much narrower the view is than the usual, 1 for not at all
bool Aiming(uint32_t player);

}  // namespace game_controls
