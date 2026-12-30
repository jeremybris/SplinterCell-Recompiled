#include "unreal.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <utility>

#include "kernel/kernel.h"
#include "kernel/memory.h"
#include "xdk/hle.h"

using namespace kernel;

namespace unreal {

namespace {

constexpr uint32_t kNames = 0x33834C;                                       // table of entries by number, their text at +0xC
constexpr uint32_t kStateFrame = 0x0C, kName = 0x20, kClass = 0x24;         // of an object
constexpr uint32_t kFrameState = 0x1C;                                      // of a state frame
constexpr uint32_t kSuper = 0x2C, kProperties = 0x38;                       // of a class
constexpr uint32_t kNext = 0x30, kOffset = 0x44;                            // of a property

}  // namespace

bool Same(const std::string& a, const char* b) {
    return std::equal(a.begin(), a.end(), b, b + std::strlen(b), [](char x, char y) { return (x | 0x20) == (y | 0x20); });
}

std::string NameOf(uint32_t object) {
    std::string s;
    const uint32_t names = R32(kNames);
    const uint32_t entry = object && names ? R32(names + 4 * R32(object + kName)) : 0;
    for (uint32_t at = entry + 0xC; entry && s.size() < 63; at += 2) {
        const uint16_t c = R16(at);
        if (!c) break;
        s += char(c);
    }
    return s;
}

std::string StateOf(uint32_t object) {
    const uint32_t frame = object ? R32(object + kStateFrame) : 0;
    return NameOf(frame ? R32(frame + kFrameState) : 0);
}

bool IsA(uint32_t object, const char* class_name) {
    int depth = 0;
    for (uint32_t c = object ? R32(object + kClass) : 0; c && depth < 32; c = R32(c + kSuper), ++depth)
        if (Same(NameOf(c), class_name)) return true;
    return false;
}

uint32_t Offset(uint32_t object, const char* property) {
    // classes stay where they are: another level is another start of the program
    static std::map<std::pair<uint32_t, std::string>, uint32_t> found;
    const uint32_t cls = object ? R32(object + kClass) : 0;
    if (!cls) return 0;
    auto [it, fresh] = found.try_emplace({cls, property}, 0);
    if (!fresh) return it->second;
    int depth = 0;
    for (uint32_t c = cls; c && depth < 32; c = R32(c + kSuper), ++depth)
        for (uint32_t p = R32(c + kProperties), n = 0; p && n < 4096; p = R32(p + kNext), ++n)
            if (Same(NameOf(p), property)) return it->second = R16(p + kOffset);
    return 0;
}

uint32_t Object(uint32_t object, const char* property) {
    const uint32_t at = Offset(object, property);
    return at ? R32(object + at) : 0;
}

float Float(uint32_t object, const char* property, float none) {
    const uint32_t at = Offset(object, property);
    return at ? GF(object + at) : none;
}

}  // namespace unreal
