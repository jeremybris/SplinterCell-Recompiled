// The game's button prompts name keys while the keyboard or the mouse was used last, and are the game's own pictures again after
// a press on a controller: the line of buttons at the bottom of a menu, and INTERACT in play.
#include <cmath>
#include <cstring>
#include <string>

#include "common/bindings.h"
#include "common/controls.h"
#include "menu.h"
#include "unreal.h"

using namespace kernel;
using namespace menu_ui;

namespace {

bool g_names = false;     // the line of buttons is being drawn with names of keys
uint32_t g_icons = 0;     // the textures a script draws one of, 0 while none does

}  // namespace

// The line at the bottom of a menu's page: 0x171E72 (this = menu; canvas, x, y, w, h, then five times a picture and its text,
// both 0 for none, the rightmost last; ret 0x3C). It measures each text and puts the picture after it.
X86_EXTERN_FUNC(__imp__sub_00171E72);
X86_FUNC(sub_00171E72) {
    constexpr uint32_t kSlots = 5, kFirst = 5, kMax = 64;
    static const char* const kKeys[kSlots + 1] = {"", "ENTER", "ESC", "Q", "R", "P"};  // of A, B, X, Y and START; see pad_input.cpp
    static const uint32_t text = mem::AllocSystem(kSlots * kMax * 2);
    if (controls::KeyboardLast()) {
        const uint32_t args = ctx.esp + 4;
        for (uint32_t slot = 0; slot < kSlots; ++slot) {
            const uint32_t at = args + 4 * (kFirst + 2 * slot), picture = R32(at), words = R32(at + 4);
            if (!picture || picture > kSlots || !words) continue;
            const uint32_t to = text + slot * kMax * 2;
            uint32_t n = 0;
            for (uint32_t c; n < kMax - 12 && (c = R16(words + 2 * n)); ++n) W16(to + 2 * n, uint16_t(c));
            for (const char c : std::string(": ") + kKeys[picture]) W16(to + 2 * n++, uint8_t(c));
            W16(to + 2 * n, 0);
            W32(at + 4, to);
        }
        W32(args + 12, R32(args + 12) + 22);  // the room of the picture that is not there
        g_names = true;
    }
    __imp__sub_00171E72(ctx, base);
    g_names = false;
}

// the picture for a number, -1 for none: 0x16EB10 (this = menu; number; ret 4)
X86_EXTERN_FUNC(__imp__sub_0016EB10);
X86_FUNC(sub_0016EB10) {
    if (g_names) return Return(ctx, ~0u, 1);
    __imp__sub_0016EB10(ctx, base);
}

// A script draws a texture: the native 1305 at 0x14C9E0 (this = a set of textures) comes to 0x14DC40 (this = canvas; texture, w, h,
// u, v, ...; ret 0x1C). Of the menus' set only INTERACT's picture of A is drawn so.
X86_EXTERN_FUNC(__imp__sub_0014C9E0);
X86_FUNC(sub_0014C9E0) {
    g_icons = ctx.ecx;
    __imp__sub_0014C9E0(ctx, base);
    g_icons = 0;
}

X86_EXTERN_FUNC(__imp__sub_0014DC40);
X86_FUNC(sub_0014DC40) {
    constexpr uint32_t kList = 0x288, kTexture = 0x0C, kU = 0x10, kV = 0x14;  // of the set, and of one of its textures, 32 bytes each
    constexpr uint32_t kX = 0x64, kY = 0x68;                                  // of the canvas: where it draws next
    const uint32_t icons = g_icons, canvas = ctx.ecx;
    if (icons && controls::KeyboardLast()) {
        const uint32_t number = unreal::Offset(icons, "but_s_a"), list = R32(icons + kList);
        const uint32_t icon = number && list ? list + 32 * R32(icons + number) : 0;
        const std::string key = bindings::KeyFor(0);
        if (icon && !key.empty() && R32(ctx.esp + 4) == R32(icon + kTexture) && GF(ctx.esp + 16) == GF(icon + kU) &&
            GF(ctx.esp + 20) == GF(icon + kV)) {
            constexpr float kSize = 22.0f;
            const float x = GF(canvas + kX), y = GF(canvas + kY);
            const int y_text = int(std::lround(y + (kSize - float(TextHeight(ctx, canvas))) / 2));
            const uint32_t name = GuestText(key);
            g_icons = 0;
            Draw(ctx, canvas, int(x + kSize) - TextWidth(ctx, canvas, name), y_text, name);
            return Return(ctx, 0, 7);
        }
    }
    __imp__sub_0014DC40(ctx, base);
}
