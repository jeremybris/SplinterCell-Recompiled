// What the port's own parts of the game's menus share: the keys the menus get, and drawing with the game's text, boxes and
// highlight. In all of it `menu` is the menu object that draws and `canvas` the game's canvas, 640x480.
#pragma once

#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <string>

#include "common/language.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
#include "xdk/hle.h"

namespace menu_ui {

using namespace kernel;

// of the canvas
constexpr uint32_t kFont = 0x48, kBigFont = 0x30, kColor = 0x78, kDark = 0xB8, kDim = 0xBC;
constexpr uint32_t kSetPos = 0x94, kSetColor = 0x9C, kDrawText = 0xA0, kTextSize = 0xA4;  // virtual functions

// of a menu
constexpr uint32_t kMoveSound = 0x2E8, kSelectSound = 0x2EC;

enum Key : uint32_t { kUp = 1, kDown = 2, kLeft = 3, kRight = 4, kA = 9, kB = 0xC, kStart = 0x11, kBack = 0x15 };
enum Event : uint32_t { kPress = 1, kRepeat = 2, kRelease = 3 };

inline uint32_t This(X86Context& ctx, uint32_t fn, uint32_t self, std::initializer_list<uint32_t> args) {
    const uint32_t ecx = ctx.ecx;
    ctx.ecx = self;
    const uint32_t result = CallGuest(ctx, fn, args);
    ctx.ecx = ecx;
    return result;
}

inline uint32_t Virtual(X86Context& ctx, uint32_t self, uint32_t at, std::initializer_list<uint32_t> args) {
    return This(ctx, R32(R32(self) + at), self, args);
}

inline uint32_t Bits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

// UTF-16, good until the next call
inline uint32_t GuestRaw(const std::string& s) {
    constexpr uint32_t kMax = 128;
    static const uint32_t at = mem::AllocSystem(kMax * 2);
    const size_t n = std::min<size_t>(s.size(), kMax - 1);
    for (size_t i = 0; i <= n; ++i) {
        const uint16_t c = i < n ? uint8_t(s[i]) : 0;
        std::memcpy(HostPtr(at + uint32_t(2 * i)), &c, 2);
    }
    return at;
}

// a text of the port's own to be shown, in the game's language. GuestRaw is for names, keys, commands and the settings
inline uint32_t GuestText(const std::string& english) { return GuestRaw(language::Text(english)); }

inline int TextWidth(X86Context& ctx, uint32_t canvas, uint32_t text) {
    static const uint32_t size = mem::AllocSystem(8);
    Virtual(ctx, canvas, kTextSize, {text, size, size + 4});
    return int(GF(size));
}

inline int TextHeight(X86Context& ctx, uint32_t canvas) {
    static const uint32_t size = mem::AllocSystem(8);
    Virtual(ctx, canvas, kTextSize, {GuestText("S"), size, size + 4});
    return int(GF(size + 4));
}

inline void Draw(X86Context& ctx, uint32_t canvas, int x, int y, uint32_t text) {
    Virtual(ctx, canvas, kSetPos, {Bits(float(x)), Bits(float(y))});
    Virtual(ctx, canvas, kDrawText, {text, 1});
}

inline void Frame(X86Context& ctx, uint32_t menu, uint32_t canvas, int x, int y, int w, int h, uint32_t style) {
    This(ctx, 0x16EB6F, menu, {canvas, uint32_t(x), uint32_t(y), uint32_t(w), uint32_t(h), style});
}

// the dark bar behind what is chosen, and the light colour for the text on it
inline void Highlight(X86Context& ctx, uint32_t menu, uint32_t canvas, int x, int y, int w) {
    This(ctx, 0x16F852, menu, {canvas, uint32_t(x), uint32_t(y), uint32_t(w), 0x99});
    Virtual(ctx, canvas, kSetColor, {0xFF, 0xFF, 0xFF, 0xFF});
}

inline void Sound(X86Context& ctx, uint32_t menu, uint32_t which, uint32_t slot) {
    This(ctx, 0xC74F0, R32(R32(menu + 0x294) + 0x418), {R32(menu + which), slot});
}

}  // namespace menu_ui
