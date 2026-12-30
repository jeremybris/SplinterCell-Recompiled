#pragma once
#include <cstdint>

namespace extras {

// what the game's side (src/game) sends the renderer with d3d::Post, in order with its draws
enum : uint32_t {
    kOcclusion = 1,  // between the opaque and the translucent draws of the view; OcclusionPost
    kLightBegins,    // the player's view in normal light is about to be drawn
    kLightEnds,      // the world in it is drawn: its glow, the goggles and the HUD follow
};

// all floats: the camera's projection, and distance fog as amount * saturate(slope * z + offset)
struct OcclusionPost {
    float unproject_x, unproject_y;  // 1 / scale
    float centre_x, centre_y;
    float depth_z, depth_1;  // stored depth = depth_1 + depth_z / z
    float fog_slope, fog_offset, fog_amount;
};

}  // namespace extras
