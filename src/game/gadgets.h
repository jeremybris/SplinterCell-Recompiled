// Small things the files about gadgets share
#pragma once
#include <cmath>

#include "script.h"
#include "unreal.h"

namespace gadgets {

using namespace script;

inline bool InState(Ref actor, const char* state) { return actor && unreal::Same(unreal::StateOf(actor), state); }

// a sound event of the game's by its name; the name is looked for among all objects, so not in every frame
inline void Play(Ref actor, const char* sound, int slot) {
    if (const Ref s = FindObject("Sound", sound)) Call(actor, "PlaySound", {s, slot});
}
inline void PlayLater(Ref actor, const char* sound, int slot, float delay) {
    if (const Ref s = FindObject("Sound", sound)) Call(actor, "AddSoundRequest", {s, slot, delay});
}

inline bool Alive(Ref pawn) { return pawn && Get<int>(pawn, "Health") > 0; }

// the list of interactions or the quick inventory is open
inline bool Listing(Ref pc) { return InState(Get<Ref>(pc, "egi"), "s_GameInteractionMenu") || InState(Get<Ref>(pc, "myHUD"), "QuickInventory"); }

// Rotator(v) of the scripts
inline Rotator Direction(Vector v) {
    constexpr float kUnits = 32768 / 3.14159265f;
    return {int32_t(std::atan2(v.z, std::hypot(v.x, v.y)) * kUnits), int32_t(std::atan2(v.y, v.x) * kUnits), 0};
}

// Vector(r)
inline Vector Along(Rotator r) {
    constexpr float kRadians = 3.14159265f / 32768;
    const float pitch = float(r.pitch) * kRadians, yaw = float(r.yaw) * kRadians;
    return {std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch)};
}

}  // namespace gadgets
