// RECOMP, a third tab beside SOUND and VIDEO in the game's own Settings, from the main menu and the pause menu alike: the rows
// of the F10 panel (app::panel::SettingsRows), drawn with the game's own text, box and arrows.
//
// Settings is one object of the menus. +0x2D8 is its tab and +0x2D4 the row chosen, 0 for the row of tabs; a flag of the menu
// that owns it says that the player went into the page below the tabs. The game's code only knows tabs 0 and 1, so all
// input to tab 2 is taken here, except for B, which leaves the page or the menu as ever.
#include <algorithm>
#include <string>
#include <vector>

#include "app/panel.h"
#include "core/log.h"
#include "cursor.h"
#include "menu.h"

using namespace kernel;
using namespace menu_ui;

namespace {

constexpr uint32_t kChosen = 0x2D4, kTab = 0x2D8;
constexpr uint32_t kSlider = 0x37C;                      // bit 0: a slider is being set
constexpr uint32_t kBusy = 0x3A0, kBusyBits = 0x30;      // saving, or its error message
constexpr uint32_t kInPage = 0x57C;                      // bit 0, in the owner

constexpr uint32_t kRecomp = 2;  // the new tab
constexpr int kTabs = 3;
constexpr int kRows = 6;  // that fit on the page
constexpr int kRowPitch = 24;

std::vector<app::panel::MenuRow> g_rows;
int g_row = 0, g_first = 0;  // chosen, at the top
int g_age = 0;               // pictures since the rows were read

// which of the four arrows below the page are lit
void Arrows(X86Context& ctx, uint32_t menu, bool left, bool up, bool right, bool down) {
    This(ctx, 0x16EAD3, menu, {left, up, right, down});
}

uint32_t InPageFlag(uint32_t menu) { return R32(R32(R32(menu + 0x554) + 0x2DC) + 0x3B0) + kInPage; }

void ReadRows() {
    g_rows = app::panel::SettingsRows();
    g_age = 0;
    g_row = std::clamp(g_row, 0, std::max(int(g_rows.size()) - 1, 0));
    g_first = std::clamp(g_first, std::max(g_row - kRows + 1, 0), g_row);
}

void RowArrows(X86Context& ctx, uint32_t menu) { Arrows(ctx, menu, true, g_row > 0, true, g_row + 1 < int(g_rows.size())); }

void Move(X86Context& ctx, uint32_t menu, int step) {
    const int to = g_row + step;
    if (to < 0 || to >= int(g_rows.size())) return;
    g_row = to;
    g_first = std::clamp(g_first, std::max(g_row - kRows + 1, 0), g_row);
    RowArrows(ctx, menu);
    Sound(ctx, menu, kMoveSound, 0);
}

void Change(X86Context& ctx, uint32_t menu, int step) {
    if (g_rows.empty() || g_rows[size_t(g_row)].greyed) return;
    app::panel::StepSettingsRow(std::string(g_rows[size_t(g_row)].label), step);
    ReadRows();
    Sound(ctx, menu, kMoveSound, 0);
    LOGR("recomp menu: %s = %s", g_rows[size_t(g_row)].label.c_str(), g_rows[size_t(g_row)].value.c_str());
}

// The panel's values in the width there is: without what it adds in brackets
std::string Short(const std::string& value) {
    std::string s = value.substr(0, value.find(" ("));
    for (char& c : s) c = c >= 'a' && c <= 'z' ? char(c - 32) : c;
    return s;
}

}  // namespace

// ---- Input -----------------------------------------------------------------------------------------------------------
// 0x162BF0 (this = Settings; key, event, seconds; ret 12) gets the menu's keys while Settings is open.
X86_EXTERN_FUNC(__imp__sub_00162BF0);
X86_FUNC(sub_00162BF0) {
    const uint32_t menu = ctx.ecx, key = R32(ctx.esp + 4), event = R32(ctx.esp + 8);
    if ((R32(menu + kBusy) & kBusyBits) || (R32(menu + kSlider) & 1)) return __imp__sub_00162BF0(ctx, base);
    const uint32_t flag = InPageFlag(menu), tab = R32(menu + kTab);
    const bool in_page = R32(flag) & 1;
    bool taken = false;
    if (tab == kRecomp && in_page) {
        if (event == kPress || event == kRepeat) {
            taken = true;
            if (key == kUp || key == kDown) Move(ctx, menu, key == kDown ? 1 : -1);
            else if (event == kPress && (key == kLeft || key == kRight)) Change(ctx, menu, key == kRight ? 1 : -1);
        } else if (key == kA || key == kStart) {
            taken = true;
            if (event == kRelease && key == kA) Change(ctx, menu, 1);
        }
    } else if (tab == kRecomp && event == kRelease && (key == kA || key == kStart)) {
        taken = true;
        W32(flag, R32(flag) | 1);
        W32(menu + kChosen, 1);
        RowArrows(ctx, menu);
    } else if (tab == kRecomp - 1 && !in_page && event == kPress && key == kRight) {
        taken = true;
        W32(menu + kTab, kRecomp);
        g_row = g_first = 0;
        ReadRows();
        Arrows(ctx, menu, true, false, false, false);
        Sound(ctx, menu, kMoveSound, 0);
    }
    if (taken) return Return(ctx, 1, 3);
    __imp__sub_00162BF0(ctx, base);
    // VIDEO is no longer the last tab
    if (R32(menu + kTab) == kRecomp - 1 && !(R32(flag) & 1) && (tab != kRecomp - 1 || in_page) && !(R32(menu + kBusy) & kBusyBits))
        Arrows(ctx, menu, true, false, true, false);
}

// ---- Drawing ---------------------------------------------------------------------------------------------------------
// Both: this = Settings; canvas, x, y, width, height; ret 20.

// the row of tabs
X86_FUNC(sub_001618E0) {
    (void)base;
    const uint32_t menu = ctx.ecx, canvas = R32(ctx.esp + 4);
    const int x = int(R32(ctx.esp + 8)), y = int(R32(ctx.esp + 12)), w = int(R32(ctx.esp + 16)), h = int(R32(ctx.esp + 20));
    const bool on_tabs = R32(menu + kChosen) == 0;
    Frame(ctx, menu, canvas, x, y, w, h, on_tabs);
    W32(canvas + kFont, R32(canvas + kBigFont));
    const int text_y = y + (h - TextHeight(ctx, canvas)) / 2;
    for (int i = 0; i < kTabs; ++i) {
        // the game's names for its own two, in the console's language
        const uint32_t name = i < 2 ? This(ctx, 0x14D9C0, canvas, {i ? 0x283424u : 0x283430u}) : 0;
        const int middle = x + w * (2 * i + 1) / (2 * kTabs);
        const int left = middle - TextWidth(ctx, canvas, name ? name : GuestText("RECOMP")) / 2;
        if (R32(menu + kTab) != uint32_t(i)) W32(canvas + kColor, R32(canvas + kDim));
        else if (on_tabs) Highlight(ctx, menu, canvas, middle - 70, text_y, 140);
        else W32(canvas + kColor, R32(canvas + kDark));
        Draw(ctx, canvas, left, text_y, name ? name : GuestText("RECOMP"));
        const int by = i - int(R32(menu + kTab));
        cursor::Area tab{middle - w / (2 * kTabs), y, w / kTabs, h, {}, {}};
        if (!on_tabs && by) tab.click = {{kB}}, tab.again = true;
        else if (on_tabs) tab.click = cursor::Moves(by, kLeft, kRight);
        cursor::Add(tab);
    }
    Return(ctx, 0, 5);
}

// the page below VIDEO, and so for any tab but the first
X86_EXTERN_FUNC(__imp__sub_00165DD5);
X86_FUNC(sub_00165DD5) {
    const uint32_t menu = ctx.ecx, canvas = R32(ctx.esp + 4);
    const bool ours = R32(menu + kTab) == kRecomp;
    const int x = int(R32(ctx.esp + 8)), y = int(R32(ctx.esp + 12)), w = int(R32(ctx.esp + 16)), h = int(R32(ctx.esp + 20));
    const bool in_page = R32(menu + kChosen) != 0;
    if (!ours) {  // the three lines of VIDEO
        __imp__sub_00165DD5(ctx, base);
        cursor::AddList(menu, x, y + 12, w, 43, 1, 3, kChosen, in_page);
        return;
    }
    if (g_rows.empty() || ++g_age >= 30) ReadRows();  // the F10 panel can change a setting too
    Frame(ctx, menu, canvas, x, y, w, h, in_page);
    W32(canvas + kFont, R32(canvas + kBigFont));
    int row_y = y + (h - kRows * kRowPitch) / 2 + 3;
    for (int i = g_first; i < std::min(g_first + kRows, int(g_rows.size())); ++i, row_y += kRowPitch) {
        const bool chosen = in_page && i == g_row;
        if (chosen) Highlight(ctx, menu, canvas, x + 5, row_y, w - 10);
        else W32(canvas + kColor, R32(canvas + kDim));
        Draw(ctx, canvas, x + 20, row_y, GuestText(g_rows[size_t(i)].label));
        const std::string value = Short(g_rows[size_t(i)].value);
        const uint32_t text = GuestText(chosen && !g_rows[size_t(i)].greyed ? "<" + value + ">" : value);
        Draw(ctx, canvas, x + w - 20 - TextWidth(ctx, canvas, text), row_y, text);
        // the value goes back by a click on its < and on by one anywhere else
        const cursor::Steps there = in_page ? cursor::Moves(i - g_row, kUp, kDown) : cursor::Steps{};
        cursor::Add({x, row_y - 4, w, kRowPitch, there, cursor::Then(there, kA), !in_page});
        if (chosen) cursor::Add({x + w - 34 - TextWidth(ctx, canvas, text), row_y - 4, 34, kRowPitch, {}, {{kLeft}}});
    }
    Return(ctx, 0, 5);
}
