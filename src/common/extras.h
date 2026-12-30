#pragma once
#include <cstdint>

// The additions taken over from SCDA-XBERecomp (MIT, TGP482 and Joshhhuaaa), each with a row in the settings. Every default
// is the console's picture.
namespace extras {

extern uint32_t fov;                // degrees across a 4:3 picture, kFov the game's
extern uint32_t shadow_resolution;  // height of the shadow map, twice as wide; 0 follows the render resolution
extern uint32_t shadow_distance;    // lights that turn off by distance do so this many times further away
extern uint32_t shadow_filter;      // 0 the console's, 1 soft
extern uint32_t ambient_occlusion;  // 0 off, 1 SSAO, 2 GTAO
extern uint32_t shader_model;       // 1 the console's, 3 light that adds up past white

constexpr uint32_t kFov = 75, kMinFov = 45, kMaxFov = 140;

// Settings from a file may hold anything: these are in range
uint32_t Fov();
uint32_t ShadowResolution();
uint32_t ShadowDistance();

float FovScale();  // tangent of half the chosen angle over that of the game's

void AddRows();         // from GameInfo::init
void StartRenderer();   // from GameInfo::init: installs the renderer's hooks (render_extras.cpp)

}  // namespace extras
