#include "cursor.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <string>
#include <utility>

#include "app/app.h"
#include "common/controls.h"
#include "controls.h"
#include "core/log.h"
#include "menu.h"
#include "unreal.h"

using namespace kernel;
using namespace menu_ui;

float ScFrameAspect();  // hooks.cpp

namespace cursor {

namespace {

void Page(uint32_t menu);

std::vector<Area> g_adding, g_areas;  // of the page being drawn, and of the one on the screen
bool g_over = false;                  // a box has been drawn on it
bool g_drawn = false;                 // a page has been drawn to its end

int g_x = -1, g_y = -1;               // on the canvas, when last looked at
int g_wheel_rows = 1;
int g_click_x = 0, g_click_y = 0, g_tries = 0;

// The canvas is always 4:3 in the middle of the frame, and the frame as large as fits in the window.
bool OnCanvas(int& x, int& y) {
    int w = 0, h = 0;
    if (!controls::Cursor(x, y, w, h) || w <= 0 || h <= 0) return false;
    const float height = std::min(float(h), float(w) / ScFrameAspect()), scale = 480.0f / height;
    x = int(std::floor(320.0f + (float(x) - float(w) / 2) * scale));
    y = int(std::floor(240.0f + (float(y) - float(h) / 2) * scale));
    return true;
}

const Area* At(int x, int y) {
    for (auto it = g_areas.rbegin(); it != g_areas.rend(); ++it)
        if (x >= it->x && y >= it->y && x < it->x + it->w && y < it->y + it->h) return &*it;
    return nullptr;
}

void Do(X86Context& ctx, uint32_t viewport, const Steps& steps) {
    // the engine's numbers of the pad's buttons
    static constexpr std::pair<uint32_t, uint32_t> kPad[] = {{kUp, 0xD4}, {kDown, 0xD6}, {kLeft, 0xD7}, {kRight, 0xD5},
                                                             {kA, 0xCA},  {0xA, 0xCB},   {0xB, 0xC8},   {kB, 0xC9},   {kStart, 0xD3},
                                                             {kBack, 0xD0}};
    for (const Step& s : steps) {
        if (!s.key) W32(s.at, s.value);
        for (const auto& [key, pad] : kPad)
            if (s.key == key) game_controls::Tap(ctx, viewport, pad);
    }
}

// ---- What is on the pages the port draws nothing of itself

// of Settings and of the saved games: not on its tabs
bool InPage(uint32_t menu) {
    return R32(R32(R32(R32(menu + 0x554) + 0x2DC) + 0x3B0) + 0x57C) & 1;
}

// The pause menu: three pictures at the left, each a page with its own headings. first and second say how far in the player is:
// -1 for at the pictures, then which heading, and whether it is left for what is below.
void PausePage(uint32_t menu, int page, int heading, bool below) {
    constexpr int kTop[] = {116, 185, 258};
    const bool at_pictures = heading < 0;
    for (int i = 0; i < 3; ++i) {
        Area a{70, kTop[i], 48, 60, {}, {}};
        if (i != page) a.click = at_pictures ? Moves(i - page, kUp, kDown) : Steps{{kB}}, a.again = true;
        else if (at_pictures) a.click = {{kA}};
        Add(a);
    }
    if (page > 1) return;  // MAIN MENU's lines are drawn by quit_button.cpp
    for (int i = 0; i < 3; ++i) {
        Area a{199 + 150 * i - 62, 92, 124, 24, {}, {}};
        if (at_pictures) a.click = {{kA}}, a.again = true;
        else if (i != heading) a.click = below ? Steps{{kB}} : Moves(i - heading, kLeft, kRight), a.again = true;
        else if (!below) a.click = {{kA}};
        Add(a);
    }
    if (page == 0 && !at_pictures) {
        constexpr int kItems = 5, kPitch = 82;
        for (int i = 0; i < kItems; ++i) {
            Area a{148 + kPitch * i, 126, 78, 52, {}, {}};
            if (!below) a.click = {{kA}}, a.again = true;
            else a.click = Moves(i - int(R32(menu + 0x438)), kLeft, kRight);
            Add(a);
        }
    }
    if (at_pictures) Add({140, 126, 420, 214, {}, {{kA}}});
}

void Page(uint32_t menu) {
    const std::string page = unreal::StateOf(menu);
    if (unreal::Same(page, "s_Inventory")) PausePage(menu, 0, int(R32(menu + 0x440)), R32(menu + 0x43C) != 0);
    if (unreal::Same(page, "s_GameInfo")) PausePage(menu, 1, int(R32(menu + 0x3CC)), R32(menu + 0x51C) & 1);
    if (unreal::Same(page, "s_MainMenu")) PausePage(menu, 2, int(R32(menu + 0x3B4)), false);
    if (unreal::Same(page, "s_LoadGame"))
        for (int i = 0; i < 2; ++i)  // CHECK POINTS and LEVELS
            Add({70 + 250 * i, 141, 250, 40, {}, InPage(menu) ? Steps{{kB}} : Moves(i - int(R32(menu + 0x3DC) & 1), kLeft, kRight), InPage(menu)});
    if (unreal::Same(page, "s_Controller")) {  // one picture of a pad beside the next
        Add({60, 126, 130, 214, {}, {{kLeft}}});
        Add({190, 126, 260, 214, {}, {{kA}}});
        Add({450, 126, 130, 214, {}, {{kRight}}});
    }
    if (unreal::Same(page, "s_KeyBoard")) {
        constexpr uint32_t kRow = 0x2D4, kColumn = 0x2D8;
        auto key = [&](int x, int y, int w, uint32_t row, uint32_t column) {
            const Steps there = {{0, menu + kRow, row}, {0, menu + kColumn, column}};
            Steps press = there;
            press.push_back({kA});
            Add({x, y, w, 22, there, press});
        };
        for (uint32_t row = 0; row < 5; ++row)
            for (uint32_t column = 0; column < (row < 4 ? 8u : 6u); ++column) key(197 + 31 * int(column), 146 + 22 * int(row), 31, row, column);
        key(383, 234, 62, 4, 6);
        key(270, 256, 100, 5, 0);
    }
}

}  // namespace

void Add(Area area) {
    if (!g_over) g_adding.push_back(std::move(area));
}

Steps Moves(int by, uint32_t less, uint32_t more) { return Steps(size_t(std::abs(by)), Step{by < 0 ? less : more}); }

Steps Then(Steps steps, uint32_t key) {
    steps.push_back({key});
    return steps;
}

void AddList(uint32_t menu, int x, int top, int w, int pitch, int first, int count, uint32_t chosen_at, bool in_list) {
    const int chosen = int(R32(menu + chosen_at));
    for (int i = first; i < first + count; ++i) {
        Area a{x, top + pitch * (i - first), w, pitch, {}, {}};
        if (in_list) a.hover = Moves(i - chosen, kUp, kDown), a.click = Then(a.hover, kA);
        else a.click = {{kA}}, a.again = true;
        Add(std::move(a));
    }
}

void PageDone(uint32_t menu) {
    Page(menu);
    g_drawn = true;
}

void Box(std::vector<Area> areas) {
    g_adding = std::move(areas);
    g_over = g_drawn = true;
}

bool Over(int x, int y, int w, int h) { return controls::KeyboardLast() && g_x >= x && g_x < x + w && g_y >= y && g_y < y + h; }

void WheelRows(int rows) { g_wheel_rows = rows; }
int TakeRows() { return controls::TakeWheel() * std::exchange(g_wheel_rows, 1); }

void Forget() {
    g_adding.clear();
    g_areas.clear();
    g_over = g_drawn = false;
    g_tries = 0;
    controls::TakeClick();
}

void Work(X86Context& ctx, uint32_t viewport) {
    if (g_drawn) {
        g_areas = std::exchange(g_adding, {});
        g_drawn = g_over = false;
    } else if (g_tries) {
        return;  // the page has not changed yet
    }
    int x = 0, y = 0;
    const bool there = OnCanvas(x, y), clicked = controls::TakeClick();
    if (clicked && there) g_click_x = x, g_click_y = y, g_tries = 8;
    if (g_tries) {
        const Area* a = At(g_click_x, g_click_y);
        const bool plain = std::all_of(g_areas.begin(), g_areas.end(), [](const Area& b) { return b.button; });
        const Steps steps = a ? a->click : plain ? Steps{{kA}} : Steps{};
        g_tries = a && a->again ? g_tries - 1 : 0;
        g_x = x, g_y = y;
        if (!steps.empty()) LOGI("cursor: click at %d,%d: %d steps", g_click_x, g_click_y, int(steps.size()));
        return Do(ctx, viewport, steps);
    }
    if (!there || (x == g_x && y == g_y)) return;
    const bool first = g_x < 0;
    g_x = x, g_y = y;
    if (first) return;
    if (const Area* a = At(x, y)) Do(ctx, viewport, a->hover);
}

}  // namespace cursor

// ---- The game's pages ------------------------------------------------------------------------------------------------
// All of them: this = menu; canvas, x, y, width, height; ret 20.

using cursor::Add;
using cursor::Moves;
using cursor::Then;

namespace {

struct Place {
    uint32_t menu, canvas;
    int x, y, w, h;
    explicit Place(X86Context& ctx)
        : menu(ctx.ecx), canvas(R32(ctx.esp + 4)), x(int(R32(ctx.esp + 8))), y(int(R32(ctx.esp + 12))), w(int(R32(ctx.esp + 16))),
          h(int(R32(ctx.esp + 20))) {}
};

int LineHeight(X86Context& ctx, uint32_t canvas, uint32_t font) {
    const uint32_t was = R32(canvas + kFont);
    W32(canvas + kFont, R32(canvas + font));
    const int height = TextHeight(ctx, canvas);
    W32(canvas + kFont, was);
    return height;
}

constexpr uint32_t kSmallFont = 0x2C;

uint32_t g_box = 0;          // the menu whose YES / NO box is being drawn
int g_lines[4] = {};         // where its answers are

}  // namespace

// a box with a question, 0x172D6E (this = menu; canvas, kind, ...; ret 0x24). The frame drawn last in it is around the answers
X86_EXTERN_FUNC(__imp__sub_00172D6E);
X86_FUNC(sub_00172D6E) {
    const uint32_t menu = ctx.ecx, canvas = R32(ctx.esp + 4);
    g_box = menu;
    g_lines[3] = 0;
    __imp__sub_00172D6E(ctx, base);
    g_box = 0;
    std::vector<cursor::Area> answers;
    if (g_lines[3]) {
        const int pitch = LineHeight(ctx, canvas, kBigFont), count = std::clamp((g_lines[3] - 10 + pitch / 2) / std::max(pitch, 1), 1, 4);
        const int chosen = int(R32(menu + 0x384));
        for (int i = 0; i < count; ++i) {
            const cursor::Steps there = Moves(i - chosen, kUp, kDown);
            answers.push_back({g_lines[0], g_lines[1] + 5 + pitch * i, g_lines[2], pitch, there, Then(there, kA)});
        }
    }
    cursor::Box(std::move(answers));
}

X86_EXTERN_FUNC(__imp__sub_0016EB6F);
X86_FUNC(sub_0016EB6F) {  // a frame
    if (g_box == ctx.ecx && g_box)
        for (uint32_t i = 0; i < 4; ++i) g_lines[i] = int(R32(ctx.esp + 8 + 4 * i));
    __imp__sub_0016EB6F(ctx, base);
}

// the list of players
X86_EXTERN_FUNC(__imp__sub_00168778);
X86_FUNC(sub_00168778) {
    const Place b(ctx);
    __imp__sub_00168778(ctx, base);
    const int pitch = LineHeight(ctx, b.canvas, kBigFont) + 10, first = int(R32(b.menu + 0x3AC)), chosen = int(R32(b.menu + 0x3A8));
    int i = 0;
    for (uint32_t p = R32(R32(R32(b.menu + 0x294) + 0x424) + 0x2C); p && i < 100; p = R32(p + 0x30), ++i) {
        if (i < first || i >= first + 6) continue;
        const cursor::Steps there = Moves(i - chosen, kUp, kDown);
        Add({b.x + 10, b.y + 12 + pitch * (i - first) - 5, b.w - 20, pitch, there, Then(there, kA)});
    }
}

// a player's settings: three lines in a box and SAVE below it
X86_EXTERN_FUNC(__imp__sub_0016908C);
X86_FUNC(sub_0016908C) {
    const Place b(ctx);
    __imp__sub_0016908C(ctx, base);
    const int chosen = int(R32(b.menu + 0x2D0));
    const int pitch = LineHeight(ctx, b.canvas, kBigFont) + LineHeight(ctx, b.canvas, kSmallFont) + 5;
    for (int i = 0; i < 4; ++i) {
        const cursor::Steps there = Moves(i - chosen, kUp, kDown);
        const int y = i < 3 ? b.y + 12 + (143 - 3 * pitch) / 2 + pitch * i : b.y + b.h - 0x33;
        Add({b.x + 0x6B, y, b.w - 0xD6, i < 3 ? pitch : 0x27, there, Then(there, kA)});
    }
}

X86_EXTERN_FUNC(__imp__sub_00166EF8);
X86_FUNC(sub_00166EF8) {  // where to save
    const Place b(ctx);
    __imp__sub_00166EF8(ctx, base);
    cursor::AddList(b.menu, b.x, b.y + 5, b.w, LineHeight(ctx, b.canvas, kSmallFont) * 3 / 2, 0, 3, 0x3B8, true);
}

X86_EXTERN_FUNC(__imp__sub_0016BEE7);
X86_FUNC(sub_0016BEE7) {  // the levels to load; the saved games are in checkpoint.cpp
    const Place b(ctx);
    __imp__sub_0016BEE7(ctx, base);
    constexpr int kSeen = 7;
    const uint32_t control = R32(b.menu + 0x294);
    // as many as the player has opened, and downloaded ones, counted as the function does
    int count = int(R32(R32(control + 0x764) + 0x2E4));
    count += R32(control + 0x77C) & 1 ? int(R32(0x2D5E54)) - int(R32(0x2D5E4C)) : int(R32(0x2D5E48));
    const int first = count > kSeen ? int(R32(b.menu + 0x3E0)) : 0;
    cursor::AddList(b.menu, b.x, b.y + 5, b.w, LineHeight(ctx, b.canvas, kBigFont), first, std::clamp(count, 0, kSeen), 0x3D4, cursor::InPage(b.menu));
}

// the volumes: a click on a bar moves its slider there. The game changes the one it has open, a step at a time, from the value
// at 0x414, and sets the volume with each step
X86_EXTERN_FUNC(__imp__sub_00165B86);
X86_FUNC(sub_00165B86) {
    const Place b(ctx);
    __imp__sub_00165B86(ctx, base);
    constexpr uint32_t kChosen = 0x2D4, kOpen = 0x37C, kValue = 0x414;
    constexpr int kFirst = 7, kPitch = 34, kBars = 10, kBarWidth = 150;
    const bool in_page = R32(b.menu + kChosen) != 0, open = R32(b.menu + kOpen) & 1;
    const int chosen = int(R32(b.menu + kChosen)) - 1;
    for (int i = 0; i < 4; ++i) {
        cursor::Area line{b.x, b.y + kFirst + kPitch * i, b.w, kPitch, {}, {}};
        if (!in_page) line.click = {{kA}}, line.again = true;
        else if (open && i != chosen) line.click = {{kA}}, line.again = true;
        else if (!open) line.hover = Moves(i - chosen, kUp, kDown), line.click = line.hover;
        Add(line);
        if (!in_page || (open && i != chosen)) continue;
        for (int part = 0; part <= kBars; ++part) {
            const uint32_t value = uint32_t(100 * part / kBars);
            cursor::Steps to = line.hover;
            if (!open) to.push_back({kA});
            to.push_back({0, b.menu + kValue, value ? value - 1 : 1});
            to.push_back({value ? kRight : kLeft});
            to.push_back({kA});
            Add({b.x + b.w - 190 + kBarWidth * part / kBars - kBarWidth / kBars / 2, line.y, kBarWidth / kBars, kPitch, line.hover, to});
        }
    }
}
