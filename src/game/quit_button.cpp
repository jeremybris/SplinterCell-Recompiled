// QUIT GAME, a line below CREDITS in the main menu and below EXIT in the pause menu's MAIN MENU page. It asks first, in the
// game's own YES / NO box, and then ends the program as closing its window does. (EXIT itself goes back to the main menu.)
//
// The game's code has no such line: it is drawn here with the others, and chosen and answered here before the game sees the
// key. In the main menu it has a number the game does not use; in the pause menu it is one more than the game's last.
//
// DOWNLOAD LEVELS is left out of the main menu: it starts a program of Xbox Live's that this port does not have.
#include "app/app.h"
#include "core/log.h"
#include "cursor.h"
#include "menu.h"
#include "recomp_menu.h"

using namespace kernel;
using namespace menu_ui;

namespace {

constexpr uint32_t kAnswer = 0x384;  // of a menu: the line chosen in a box, 0 for YES

// the main menu
constexpr uint32_t kMainChosen = 0x39C;
constexpr uint32_t kMainQuit = 5;                        // 4 is DOWNLOAD LEVELS, never chosen here
constexpr uint32_t kNetwork = 0x574;                     // bits 2 and 3: boxes about the network cable
constexpr uint32_t kLevelBad = 0x2D5E2C;                 // a byte: a level did not load, says a box

// the pause menu's page
constexpr uint32_t kPauseChosen = 0x3A8, kPauseCount = 0x398;
constexpr uint32_t kPauseOnTab = 0x3B4;                  // -1 on the tabs at the left, more on the page
constexpr uint32_t kPauseOther = 0x3AC, kPauseBox = 0x37C;  // bit 0 of each: in another page, the box of EXIT

uint32_t g_asking = 0;   // the menu whose box is open
uint32_t g_drawing = 0;  // the menu whose page is being drawn

bool OnLeave(uint32_t key) { return key == kB || key == kBack; }

void Ask(X86Context& ctx, uint32_t menu) {
    g_asking = menu;
    W32(menu + kAnswer, 1);  // NO
    Sound(ctx, menu, kSelectSound, 3);
}

// all keys while the box is open
void Answer(X86Context& ctx, uint32_t menu, uint32_t key, uint32_t event, uint32_t seconds) {
    const bool leave = event == kRelease && OnLeave(key);
    // the game's own handler of a YES / NO box: 0 for YES, 1 for NO, 6 for neither yet
    const uint32_t answer = leave ? 1 : This(ctx, 0x16F005, menu, {0, key, event, seconds});
    if (leave) Sound(ctx, menu, kSelectSound, 3);
    if (answer > 1) return;
    g_asking = 0;
    if (answer) return;
    LOGR("quit from the menu");
    app::Quit();
}

// a line in the middle of its box, y the middle of the line
void Line(X86Context& ctx, uint32_t menu, uint32_t canvas, int x, int y, uint32_t text, bool chosen) {
    const int w = TextWidth(ctx, canvas, text);
    y -= 8;  // half the height of the game's big font
    x -= w / 2;
    if (chosen) Highlight(ctx, menu, canvas, x - 8, y, w + 16);
    else W32(canvas + kColor, R32(canvas + kDim));
    Draw(ctx, canvas, x, y, text);
}

uint32_t Localized(X86Context& ctx, uint32_t canvas, uint32_t name) { return This(ctx, 0x14D9C0, canvas, {name}); }

}  // namespace

// ---- Main menu -------------------------------------------------------------------------------------------------------

// 0x1610C2 (this = menu; ret 8): the main menu opens
X86_EXTERN_FUNC(__imp__sub_001610C2);
X86_FUNC(sub_001610C2) {
    g_asking = 0;
    __imp__sub_001610C2(ctx, base);
}

// 0x167868 (this = menu; key, event, seconds; ret 12) gets the keys
X86_EXTERN_FUNC(__imp__sub_00167868);
X86_FUNC(sub_00167868) {
    const uint32_t menu = ctx.ecx, key = R32(ctx.esp + 4), event = R32(ctx.esp + 8);
    // the game's own boxes come first
    if ((R32(kLevelBad) & 0xFF) || (R32(menu + kNetwork) & 0xC) || (R32(menu + 0x3A0) & 0x10) || (R32(menu + 0x3D0) & 6))
        return __imp__sub_00167868(ctx, base);
    if (g_asking == menu) {
        Answer(ctx, menu, key, event, R32(ctx.esp + 12));
        return Return(ctx, 1, 3);
    }
    const uint32_t chosen = R32(menu + kMainChosen);
    if ((event == kPress || event == kRepeat) && (key == kUp || key == kDown)) {
        const uint32_t lines[] = {0, 1, 2, 3, kMainQuit};
        const int count = 5;
        int at = 0;
        while (at < count - 1 && lines[at] != chosen) ++at;
        W32(menu + kMainChosen, lines[(at + (key == kDown ? 1 : count - 1)) % count]);
        Sound(ctx, menu, kMoveSound, 3);
        return Return(ctx, 0, 3);
    }
    if (chosen == kMainQuit && event == kRelease && (key == kA || key == kStart)) {
        Ask(ctx, menu);
        return Return(ctx, 0, 3);
    }
    __imp__sub_00167868(ctx, base);
}

// 0x16118E (this = menu; canvas, x, y, width, height; ret 20) draws the lines in one box, where the game has two
X86_FUNC(sub_0016118E) {
    (void)base;
    const uint32_t menu = ctx.ecx, canvas = R32(ctx.esp + 4);
    const int x = int(R32(ctx.esp + 8)), y = int(R32(ctx.esp + 12)), w = int(R32(ctx.esp + 16));
    const uint32_t chosen = R32(menu + kMainChosen);
    W32(canvas + kFont, R32(canvas + kBigFont));
    Frame(ctx, menu, canvas, x + 0x39, y + 0x16, 0x196, 0xB2, 1);
    // START, SETTINGS, DVDFEATURE, CREDIT in the game's localization
    const uint32_t names[] = {0x2833C8, 0x282D14, 0x2833D4, 0x2833EC};
    const int middle = x + w / 2, first = y + 55, pitch = 28;
    for (uint32_t i = 0; i < 4; ++i) Line(ctx, menu, canvas, middle, first + pitch * int(i), Localized(ctx, canvas, names[i]), i == chosen);
    Line(ctx, menu, canvas, middle, first + pitch * 4, GuestText("QUIT GAME"), chosen == kMainQuit);
    for (int i = 0; i < 5; ++i) {
        const cursor::Steps there = cursor::Moves(i - int(std::min(chosen, 4u)), kUp, kDown);
        cursor::Add({x + 0x39, first + pitch * i - pitch / 2, 0x196, pitch, there, cursor::Then(there, kA)});
    }
    Return(ctx, 0, 5);
}

// 0x16A853 (this = menu; ret 8) draws the whole page
X86_EXTERN_FUNC(__imp__sub_0016A853);
X86_FUNC(sub_0016A853) {
    g_drawing = ctx.ecx;
    __imp__sub_0016A853(ctx, base);
    g_drawing = 0;
}

// ---- Pause menu ------------------------------------------------------------------------------------------------------

// 0x15B72E (this = menu; ret 8): the page opens, and counts its lines
X86_EXTERN_FUNC(__imp__sub_0015B72E);
X86_FUNC(sub_0015B72E) {
    const uint32_t menu = ctx.ecx;
    g_asking = 0;
    __imp__sub_0015B72E(ctx, base);
    W32(menu + kPauseCount, R32(menu + kPauseCount) + 1);  // the game's code moves through the lines by this
}

// 0x15F156 (this = menu; key, event, seconds; ret 12) gets the keys
X86_EXTERN_FUNC(__imp__sub_0015F156);
X86_FUNC(sub_0015F156) {
    const uint32_t menu = ctx.ecx, key = R32(ctx.esp + 4), event = R32(ctx.esp + 8);
    if ((R32(menu + kPauseOther) & 1) || (R32(menu + kPauseBox) & 1)) return __imp__sub_0015F156(ctx, base);
    if (g_asking == menu) {
        Answer(ctx, menu, key, event, R32(ctx.esp + 12));
        return Return(ctx, 1, 3);
    }
    if (event == kRelease && key == kA && int32_t(R32(menu + kPauseOnTab)) > -1 &&
        R32(menu + kPauseChosen) + 1 == R32(menu + kPauseCount)) {
        Ask(ctx, menu);
        return Return(ctx, 0, 3);
    }
    __imp__sub_0015F156(ctx, base);
}

// 0x159831 (this = menu; canvas, x, y, width, height; ret 20) draws the box and its lines
X86_FUNC(sub_00159831) {
    (void)base;
    const uint32_t menu = ctx.ecx, canvas = R32(ctx.esp + 4);
    const int x = int(R32(ctx.esp + 8)), y = int(R32(ctx.esp + 12)), w = int(R32(ctx.esp + 16)), h = int(R32(ctx.esp + 20));
    const uint32_t kLoad = 0x272384, kProfile = 0x282D34, kSettings = 0x282D14, kExit = 0x282D28;
    // two lines of the game's instead of four in its demo mode
    const bool few = R32(R32(menu + 0x28C) + 0x31C) & 1;
    const uint32_t names[] = {few ? kSettings : kLoad, few ? kExit : kProfile, kSettings, kExit};
    const int count = int(R32(menu + kPauseCount)), middle = x + w / 2;
    W32(canvas + kFont, R32(canvas + kBigFont));
    int box = TextWidth(ctx, canvas, Localized(ctx, canvas, kProfile)) + 20;
    if (box < 280) box = 300;
    Frame(ctx, menu, canvas, middle - box / 2, y + 0x2C, box, h - 0x58, 1);
    const int pitch = TextHeight(ctx, canvas) + 8;
    int line = y + (h - pitch * count) / 2 + 4;
    for (int i = 0; i < count; ++i, line += pitch) {
        const uint32_t text = i + 1 == count ? GuestText("QUIT GAME") : Localized(ctx, canvas, names[i & 3]);
        const int tw = TextWidth(ctx, canvas, text);
        if (uint32_t(i) == R32(menu + kPauseChosen) && int32_t(R32(menu + kPauseOnTab)) > -1)
            Highlight(ctx, menu, canvas, middle - tw / 2 - 10, line, tw + 20);
        else Virtual(ctx, canvas, kSetColor, {0x4D, 0x4D, 0x4D, 0xFF});
        Draw(ctx, canvas, middle - tw / 2, line, text);
    }
    cursor::AddList(menu, middle - box / 2, line - pitch * count - 4, box, pitch, 0, count, kPauseChosen, int32_t(R32(menu + kPauseOnTab)) > -1);
    Return(ctx, 0, 5);
}

// 0x15D4B7 (this = menu; ret 8) draws the whole page
X86_EXTERN_FUNC(__imp__sub_0015D4B7);
X86_FUNC(sub_0015D4B7) {
    g_drawing = ctx.ecx;
    __imp__sub_0015D4B7(ctx, base);
    g_drawing = 0;
}

// ---- The question ----------------------------------------------------------------------------------------------------

// 0x16E0FE (this = menu; canvas; ret 4) draws last on every page: the box goes under it, over the rest
X86_EXTERN_FUNC(__imp__sub_0016E0FE);
X86_FUNC(sub_0016E0FE) {
    const uint32_t menu = ctx.ecx, canvas = R32(ctx.esp + 4);
    if (g_asking == menu && g_drawing == menu) {
        This(ctx, 0x16E3B2, menu, {canvas, 0x3C, 0x58, 0x208, 0xFE});  // darkens the page
        // canvas, kind (0: YES / NO), text, two switches, a title's switch, and the title: an empty string
        This(ctx, 0x172D6E, menu, {canvas, 0, GuestText("Are you sure you want to quit the game?"), 0, 0, 0, 0, 0, 0});
    }
    recomp_menu::DrawWarning(ctx, menu, canvas);
    __imp__sub_0016E0FE(ctx, base);
    cursor::PageDone(menu);
}
