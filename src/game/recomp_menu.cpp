// RECOMP and ENHANCED, tabs beside SOUND and VIDEO in the game's own Settings, from the main menu and the pause menu alike: the
// rows of the F10 panel (app::panel::SettingsRows) and of its page ENHANCED (common/enhanced.h), drawn with the game's own
// text, box and arrows.
//
// Settings is one object of the menus. +0x2D8 is its tab and +0x2D4 the row chosen, 0 for the row of tabs; a flag of the menu
// that owns it says that the player went into the page below the tabs. The game's code only knows tabs 0 and 1, so all
// input to the tabs from 2 on is taken here, except for B, which leaves the page or the menu as ever.
#include <algorithm>
#include <chrono>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "app/panel.h"
#include "common/enhanced.h"
#include "core/log.h"
#include "cursor.h"
#include "menu.h"
#include "recomp_menu.h"

using namespace kernel;
using namespace menu_ui;

namespace {

constexpr uint32_t kChosen = 0x2D4, kTab = 0x2D8;
constexpr uint32_t kSlider = 0x37C;                      // bit 0: a slider is being set
constexpr uint32_t kBusy = 0x3A0, kBusyBits = 0x30;      // saving, or its error message
constexpr uint32_t kInPage = 0x57C;                      // bit 0, in the owner

struct Tab {
    const char* name;
    std::vector<app::panel::MenuRow> (*rows)();
    void (*step)(const std::string& label, int step);
    bool headings;  // its sections are shown
};
constexpr Tab kOurs[] = {{"RECOMP", app::panel::SettingsRows, app::panel::StepSettingsRow, false},
                         {"ENHANCED", enhanced::Rows, enhanced::StepRow, true}};
constexpr uint32_t kFirst = 2;  // of ours, after the game's two
constexpr uint32_t kTabs = kFirst + uint32_t(std::size(kOurs));
constexpr int kRows = 6;  // that fit on the page
constexpr int kRowPitch = 24;
constexpr uint32_t kSmallFont = 0x2C;  // of the canvas

std::vector<app::panel::MenuRow> g_rows;  // of the open tab. One without a label is a section's heading
int g_row = 0, g_first = 0;  // chosen, at the top
int g_age = 0;               // pictures since the rows were read
bool g_headings = false;     // of the open tab

// which of the four arrows below the page are lit
void Arrows(X86Context& ctx, uint32_t menu, bool left, bool up, bool right, bool down) {
    This(ctx, 0x16EAD3, menu, {left, up, right, down});
}

uint32_t InPageFlag(uint32_t menu) { return R32(R32(R32(menu + 0x554) + 0x2DC) + 0x3B0) + kInPage; }

bool Heading(int row) { return g_rows[size_t(row)].label.empty(); }

// the next row that can be chosen, or from itself
int Next(int from, int step) {
    for (int to = from + step; to >= 0 && to < int(g_rows.size()); to += step)
        if (!Heading(to)) return to;
    return from;
}

// The page's first line is always a heading: that of the section, over the row that would stand there, if it is not one itself
bool Covered(int row) { return row == g_first && !Heading(row) && !g_rows[size_t(row)].section.empty() && g_headings; }

void ShowRow() {
    const int top = g_row > 0 && g_headings ? g_row - 1 : g_row;
    g_first = std::clamp(g_first, std::max(g_row - kRows + 1, 0), top);
    if (Covered(g_first) && g_first < top && Heading(g_first + 1)) ++g_first;  // no heading right above the next
}

void ReadRows(uint32_t tab) {
    const Tab& t = kOurs[tab - kFirst];
    g_rows.clear();
    g_headings = t.headings;
    std::string section;
    for (app::panel::MenuRow& row : t.rows()) {
        if (t.headings && row.section != section) g_rows.push_back({section = row.section, "", ""});
        g_rows.push_back(std::move(row));
    }
    g_age = 0;
    g_row = std::clamp(g_row, 0, std::max(int(g_rows.size()) - 1, 0));
    if (!g_rows.empty() && Heading(g_row)) g_row = Next(g_row, 1);
    ShowRow();
}

void RowArrows(X86Context& ctx, uint32_t menu) { Arrows(ctx, menu, true, Next(g_row, -1) != g_row, true, Next(g_row, 1) != g_row); }

void Move(X86Context& ctx, uint32_t menu, int step) {
    const int to = Next(g_row, step);
    if (to == g_row) return;
    g_row = to;
    ShowRow();
    RowArrows(ctx, menu);
    Sound(ctx, menu, kMoveSound, 0);
}

// A key that stays down: how many more times it counts by now. Slowly at first, then faster, as there are sixty rows
using Clock = std::chrono::steady_clock;
uint32_t g_held = 0;  // the key
Clock::time_point g_held_since;
int g_held_done = 0;
void Hold(uint32_t key) { g_held = key, g_held_since = Clock::now(), g_held_done = 0; }
int Repeats(uint32_t key) {
    if (key != g_held) Hold(key);
    const float t = std::chrono::duration<float>(Clock::now() - g_held_since).count();
    const float due = 10 * std::clamp(t - 0.4f, 0.0f, 0.8f) + 20 * std::clamp(t - 1.2f, 0.0f, 1.0f) + 40 * std::max(t - 2.2f, 0.0f);
    const int more = int(due) - g_held_done;
    g_held_done = int(due);
    return std::min(more, 4);
}

// a plain number or percentage: left and right go on while they are held
bool Counts(const std::string& value) { return value.find_first_not_of("0123456789%") == std::string::npos; }

void OpenTab(X86Context& ctx, uint32_t menu, uint32_t tab) {
    W32(menu + kTab, tab);
    g_row = g_first = 0;
    ReadRows(tab);
    Arrows(ctx, menu, true, false, tab + 1 < kTabs, false);
    Sound(ctx, menu, kMoveSound, 0);
}

void Change(X86Context& ctx, uint32_t menu, int step) {
    if (g_rows.empty() || g_rows[size_t(g_row)].greyed) return;
    const uint32_t tab = R32(menu + kTab);
    kOurs[tab - kFirst].step(std::string(g_rows[size_t(g_row)].label), step);
    ReadRows(tab);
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

bool g_drawn = false;  // Settings, on the page that is being drawn

void recomp_menu::DrawWarning(X86Context& ctx, uint32_t menu, uint32_t canvas) {
    const char* text = std::exchange(g_drawn, false) ? app::panel::Warning() : nullptr;
    if (!text) return;
    W32(menu + 0x384, 0);                                        // the answer chosen
    This(ctx, 0x16E3B2, menu, {canvas, 0x3C, 0x58, 0x208, 0xFE});  // darkens the page
    // as in quit_button.cpp, but of the kind 1: OK
    This(ctx, 0x172D6E, menu, {canvas, 1, GuestText(text), 0, 0, 0, 0, 0, 0});
}

// ---- Input -----------------------------------------------------------------------------------------------------------
// 0x162BF0 (this = Settings; key, event, seconds; ret 12) gets the menu's keys while Settings is open.
X86_EXTERN_FUNC(__imp__sub_00162BF0);
X86_FUNC(sub_00162BF0) {
    const uint32_t menu = ctx.ecx, key = R32(ctx.esp + 4), event = R32(ctx.esp + 8);
    if (app::panel::Warning()) {  // only its OK, until it is given
        if (event == kRelease && (key == kA || key == kStart)) {
            app::panel::CloseWarning();
            Sound(ctx, menu, kSelectSound, 0);
        }
        return Return(ctx, 1, 3);
    }
    if ((R32(menu + kBusy) & kBusyBits) || (R32(menu + kSlider) & 1)) return __imp__sub_00162BF0(ctx, base);
    const uint32_t flag = InPageFlag(menu), tab = R32(menu + kTab);
    const bool in_page = R32(flag) & 1, ours = tab >= kFirst && tab < kTabs;
    bool taken = false;
    if (ours && in_page) {
        if (event == kPress || event == kRepeat) {
            taken = true;
            if (event == kPress) Hold(key);
            if (key >= kUp && key <= kRight) {
                const bool rows = key == kUp || key == kDown;
                int times = event == kPress ? 1 : Repeats(key);
                if (event == kRepeat && !rows && (g_rows.empty() || !Counts(g_rows[size_t(g_row)].value))) times = 0;
                for (; times > 0; --times) rows ? Move(ctx, menu, key == kDown ? 1 : -1) : Change(ctx, menu, key == kRight ? 1 : -1);
            }
        } else if (key == kA || key == kStart) {
            taken = true;
            if (event == kRelease && key == kA) Change(ctx, menu, 1);
        }
    } else if (ours && event == kRelease && (key == kA || key == kStart)) {
        taken = true;
        W32(flag, R32(flag) | 1);
        W32(menu + kChosen, 1);
        RowArrows(ctx, menu);
    } else if (!in_page && event == kPress && key == kRight && tab + 1 >= kFirst && tab + 1 < kTabs) {
        taken = true;
        OpenTab(ctx, menu, tab + 1);
    } else if (!in_page && event == kPress && key == kLeft && tab > kFirst) {
        taken = true;
        OpenTab(ctx, menu, tab - 1);
    }
    if (taken) return Return(ctx, 1, 3);
    __imp__sub_00162BF0(ctx, base);
    // VIDEO is no longer the last tab
    if (R32(menu + kTab) == kFirst - 1 && !(R32(flag) & 1) && (tab != kFirst - 1 || in_page) && !(R32(menu + kBusy) & kBusyBits))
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
    for (int i = 0; i < int(kTabs); ++i) {
        // the game's names for its own two, in the console's language
        const uint32_t name = i < 2 ? This(ctx, 0x14D9C0, canvas, {i ? 0x283424u : 0x283430u}) : 0;
        auto text = [&] { return name ? name : GuestText(kOurs[i - int(kFirst)].name); };
        const int middle = x + w * (2 * i + 1) / (2 * int(kTabs)), lit = std::min(140, w / int(kTabs) - 2);
        const int left = middle - TextWidth(ctx, canvas, text()) / 2;
        if (R32(menu + kTab) != uint32_t(i)) W32(canvas + kColor, R32(canvas + kDim));
        else if (on_tabs) Highlight(ctx, menu, canvas, middle - lit / 2, text_y, lit);
        else W32(canvas + kColor, R32(canvas + kDark));
        Draw(ctx, canvas, left, text_y, text());
        const int by = i - int(R32(menu + kTab));
        cursor::Area tab{middle - w / (2 * int(kTabs)), y, w / int(kTabs), h, {}, {}};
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
    const uint32_t tab = R32(menu + kTab);
    const int x = int(R32(ctx.esp + 8)), y = int(R32(ctx.esp + 12)), w = int(R32(ctx.esp + 16)), h = int(R32(ctx.esp + 20));
    const bool in_page = R32(menu + kChosen) != 0;
    g_drawn = true;
    if (tab < kFirst || tab >= kTabs) {  // the three lines of VIDEO
        __imp__sub_00165DD5(ctx, base);
        cursor::AddList(menu, x, y + 12, w, 43, 1, 3, kChosen, in_page);
        return;
    }
    if (g_rows.empty() || ++g_age >= 30) ReadRows(tab);  // the F10 panel can change a setting too
    Frame(ctx, menu, canvas, x, y, w, h, in_page);
    W32(canvas + kFont, R32(canvas + kBigFont));
    cursor::WheelRows(in_page ? 3 : 1);
    int row_y = y + (h - kRows * kRowPitch) / 2 + 3;
    for (int i = g_first; i < std::min(g_first + kRows, int(g_rows.size())); ++i, row_y += kRowPitch) {
        if (Heading(i) || Covered(i)) {
            W32(canvas + kColor, R32(canvas + kDark));
            Draw(ctx, canvas, x + 10, row_y, GuestText(g_rows[size_t(i)].section));
            continue;
        }
        const bool chosen = in_page && i == g_row;
        if (chosen) Highlight(ctx, menu, canvas, x + 5, row_y, w - 10);
        else W32(canvas + kColor, R32(canvas + kDim));
        const std::string value = Short(g_rows[size_t(i)].value);
        // too long for the line: the label in the small font, the same whether the row is chosen or not
        const int room = w - 48 - TextWidth(ctx, canvas, GuestText("<" + value + ">"));
        const bool small = TextWidth(ctx, canvas, GuestText(g_rows[size_t(i)].label)) > room;
        if (small) W32(canvas + kFont, R32(canvas + kSmallFont));
        Draw(ctx, canvas, x + 20, row_y, GuestText(g_rows[size_t(i)].label));
        W32(canvas + kFont, R32(canvas + kBigFont));
        const uint32_t text = GuestText(chosen && !g_rows[size_t(i)].greyed ? "<" + value + ">" : value);
        Draw(ctx, canvas, x + w - 20 - TextWidth(ctx, canvas, text), row_y, text);
        // the value goes back by a click on its < and on by one anywhere else
        const int by = int(std::count_if(g_rows.begin() + std::min(i, g_row), g_rows.begin() + std::max(i, g_row), [](const app::panel::MenuRow& r) { return !r.label.empty(); }));
        const cursor::Steps there = in_page ? cursor::Moves(i < g_row ? -by : by, kUp, kDown) : cursor::Steps{};
        cursor::Add({x, row_y - 4, w, kRowPitch, there, cursor::Then(there, kA), !in_page});
        if (chosen) cursor::Add({x + w - 34 - TextWidth(ctx, canvas, text), row_y - 4, 34, kRowPitch, {}, {{kLeft}}});
    }
    Return(ctx, 0, 5);
}
