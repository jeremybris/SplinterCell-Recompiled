// What script.cpp and script_patch.cpp know of the engine's objects in memory
#pragma once
#include <unordered_set>
#include <cstdint>
#include <string>
#include <string_view>

#include "script.h"

namespace script {

// of every object
constexpr uint32_t kStateFrame = 0x0C, kLinker = 0x10, kOuter = 0x18, kObjectFlags = 0x1C, kName = 0x20, kClass = 0x24;
// of a field: a class, state, function, struct or property
constexpr uint32_t kSuper = 0x2C, kNext = 0x30;
// of what has code: classes, states, functions; structs have the first two
constexpr uint32_t kChildren = 0x38, kSize = 0x3C, kCode = 0x40, kConstructed = 0x54;
constexpr uint32_t kFunctionFlags = 0x58, kNativeIndex = 0x5C, kFunctionBody = 0x64;  // of a function
constexpr uint32_t kDefaults = 0x4A0;                                                 // of a class
// of a property
constexpr uint32_t kCount = 0x38, kElement = 0x3A, kFlags = 0x3C, kOffset = 0x44, kNextConstructed = 0x4C;
constexpr uint32_t kInner = 0x54;  // the mask of a bool, the struct of a struct, what an array holds
constexpr uint32_t kParameter = 0x80, kOut = 0x100, kReturn = 0x400;
// of a stack frame
constexpr uint32_t kNode = 0x04, kSelf = 0x08, kAt = 0x0C, kLocals = 0x10, kStateNode = 0x1C, kProbes = 0x20;

constexpr uint32_t kNameTable = 0x33834C, kNameCount = 0x338350;
constexpr uint32_t kObjects = 0x33C420, kObjectCount = 0x33C424;
constexpr uint32_t kOpcodes = 0x30D3A0;     // the interpreter's functions by code, then the engine's own by their number
constexpr uint32_t kUnknownCode = 0x2D980;  // there for a code that means nothing

enum class Field : uint8_t { None, Property, Function, State, Class, Struct, Enum };
Field FieldOf(uint32_t object);
Kind KindOf(uint32_t property);
std::string Lower(std::string_view s);
uint32_t PropertyIn(uint32_t owner, std::string_view name);  // of it or a parent, 0 if there is none
Slot LookIn(uint32_t owner, uint32_t base, std::string_view path);
void Assign(uint32_t string, const std::string& text);  // to a string of the engine's
Value ValueOf(const Slot& s);

void ApplyPatches();
void ForgetPatches(const std::unordered_set<uint32_t>& alive);  // of code that is gone: it may be loaded again  // to what has come into memory

}  // namespace script
