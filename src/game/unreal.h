// The game's script objects by name. After SCDA-XBERecomp's game/unreal.cpp (MIT, (c) 2026 TGP482, Joshhhuaaa); this game's
// layouts, and its names are still text. Game thread.
#pragma once
#include <cstdint>
#include <string>

namespace unreal {

bool Same(const std::string& a, const char* b);  // names know no upper and lower case
std::string NameOf(uint32_t object);       // empty for none
std::string StateOf(uint32_t object);      // the state it runs
bool IsA(uint32_t object, const char* class_name);
uint32_t Offset(uint32_t object, const char* property);  // in bytes, of its class's or a parent's variable, 0 when there is none
uint32_t Object(uint32_t object, const char* property);  // what the variable holds, 0 when there is none
float Float(uint32_t object, const char* property, float none);

}  // namespace unreal
