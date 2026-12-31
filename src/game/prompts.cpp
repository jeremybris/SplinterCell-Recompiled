// The game's button prompts name keys while the keyboard or the mouse was used last, and are the game's own pictures again after
// a press on a controller: the line of buttons at the bottom of a menu, and INTERACT in play.
#include <cmath>
#include <cstring>
#include <cctype>
#include <string>

#include "common/bindings.h"
#include "common/controls.h"
#include "cursor.h"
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
    constexpr uint32_t kSlots = 5, kFirst = 5, kMax = 64, kSmallFont = 0x2C;
    constexpr int kPicture = 22, kGap = 34, kEdge = 14;
    static const char* const kNames[kSlots + 1] = {"", "ENTER", "ESC", "Q", "R", "P"};  // of A, B, X, Y and START; see pad_input.cpp
    static constexpr uint32_t kKeys[kSlots + 1] = {0, kA, kB, 0xA, 0xB, kStart};
    static const uint32_t text = mem::AllocSystem(kSlots * kMax * 2);
    const uint32_t menu = ctx.ecx, args = ctx.esp + 4, canvas = R32(args);
    const int x = int(R32(args + 4)), y = int(R32(args + 8)), w = int(R32(args + 12)), h = int(R32(args + 16));
    const bool names = controls::KeyboardLast();
    W32(canvas + kFont, R32(canvas + kSmallFont));

    int widths[kSlots] = {};
    auto name = [&](uint32_t slot, bool with_key) {
        const uint32_t at = args + 4 * (kFirst + 2 * slot), picture = R32(at), words = R32(at + 4);
        if (!picture || picture > kSlots || !words) return;
        const uint32_t to = text + slot * kMax * 2;
        uint32_t n = 0;
        for (uint32_t c; n < kMax - 12 && (c = R16(words + 2 * n)); ++n) W16(to + 2 * n, uint16_t(c));
        if (names && with_key)
            for (const char c : std::string(": ") + kNames[picture]) W16(to + 2 * n++, uint8_t(c));
        W16(to + 2 * n, 0);
        widths[slot] = TextWidth(ctx, canvas, to);
        if (names) W32(at + 4, to);
    };
    const uint32_t last = R32(args + 4 * (kFirst + 2 * (kSlots - 1)) + 4);
    for (uint32_t slot = 0; slot < kSlots; ++slot) name(slot, true);
    // HOW TO USE ME is too long with its key: the one in the middle comes first
    if (names && widths[2] && widths[4] && x + w / 2 + widths[2] / 2 > x + w - kEdge - widths[4]) {
        W32(args + 4 * (kFirst + 2 * (kSlots - 1)) + 4, last);
        name(kSlots - 1, false);
    }

    // where the function puts them: two from the left, one in the middle, two from the right
    const int picture = names ? 0 : kPicture, right = x + w - kEdge, middle = x + w / 2;
    const int left[kSlots] = {x + kEdge, x + kEdge + widths[0] + kGap, middle - (widths[2] + picture) / 2,
                              right - widths[4] - kGap - widths[3] - picture, right - widths[4] - picture};
    for (uint32_t slot = 0; slot < kSlots; ++slot) {
        const uint32_t icon = R32(args + 4 * (kFirst + 2 * slot));
        if (icon && icon <= kSlots && widths[slot]) cursor::Add({left[slot] - 4, y, widths[slot] + picture + 8, h, {}, {{kKeys[icon]}}, false, true});
    }
    if (names) W32(args + 12, uint32_t(w + kPicture));  // the room of the picture that is not there
    g_names = names;
    ctx.ecx = menu;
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
            const uint32_t name = GuestRaw(key);
            g_icons = 0;
            Draw(ctx, canvas, int(x + kSize) - TextWidth(ctx, canvas, name), y_text, name);
            return Return(ctx, 0, 7);
        }
    }
    __imp__sub_0014DC40(ctx, base);
}

// Any text of the game's: 0x3F490 (section, key, file, language, whether it may be missing; returns one of 64 buffers). The disc
// has some French ones with a hundred spaces behind them, and OK would stand far to the left of its button. The text that
// runs over the turrets' screens keeps its own: it begins with spaces too
X86_EXTERN_FUNC(__imp__sub_0003F490);
X86_FUNC(sub_0003F490) {
    __imp__sub_0003F490(ctx, base);
    const uint32_t text = ctx.eax;
    if (!language::French() || !text || R16(text) == ' ') return;
    uint32_t n = 0;
    while (n < 1024 && R16(text + 2 * n)) ++n;
    uint32_t end = n;
    while (end && R16(text + 2 * (end - 1)) == ' ') --end;
    if (n < 1024 && n - end > 2) W16(text + 2 * end, 0);
}

// A text of the game's by its name: 0x14D9C0 (name; ret 4). The pause menu's tabs say to press the A button
X86_EXTERN_FUNC(__imp__sub_0014D9C0);
X86_FUNC(sub_0014D9C0) {
    constexpr uint32_t kHelp = 0x282D5C;  // HELP_BUTTON
    const bool help = R32(ctx.esp + 4) == kHelp && controls::KeyboardLast();
    __imp__sub_0014D9C0(ctx, base);
    if (!help) return;
    std::string text;
    for (uint32_t at = ctx.eax; at && R16(at) && text.size() < 60; at += 2) text += char(R16(at));
    const bool french = language::French();  // "Appuyer A pour choisir"
    const std::string button = french ? "APPUYER A " : "THE A BUTTON";
    std::string upper = text;
    for (char& c : upper) c = char(std::toupper(uint8_t(c)));
    if (const size_t at = upper.find(button); at != std::string::npos) ctx.eax = GuestText(text.replace(at, button.size(), french ? "Appuyer ENTER " : "ENTER"));
}
