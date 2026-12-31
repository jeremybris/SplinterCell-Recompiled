// The mouse's cursor in the game's menus. The game knows no places on its pages, only a chosen line, so each page's drawing says
// here what is where, and what the pad would press to get to it. The pages go on being worked by their own code.
#pragma once
#include <cstdint>
#include <vector>

struct X86Context;

namespace cursor {

// One thing to press, a menu's key, or a word of the menu to write, as the value a slider goes to
struct Step {
    uint32_t key;  // 0 to write
    uint32_t at = 0, value = 0;
};
using Steps = std::vector<Step>;

struct Area {
    int x, y, w, h;      // on the canvas, 640x480
    Steps hover, click;
    bool again = false;  // the click only gets nearer: do it again on the page as it is then
    bool button = false; // of the line at the bottom, which says nothing about the page
};
void Add(Area area);

Steps Moves(int by, uint32_t less, uint32_t more);  // that many presses of either

Steps Then(Steps steps, uint32_t key);

// the lines of a list, first to first + count, of which the one numbered at chosen_at in the menu is lit. in_list: else a
// click has to enter it first
void AddList(uint32_t menu, int x, int top, int w, int pitch, int first, int count, uint32_t chosen_at, bool in_list);

// a box over the page takes the place of all the page has added and adds yet
void Box(std::vector<Area> areas);

bool Over(int x, int y, int w, int h);          // the mouse is there, and was used after the controller
void WheelRows(int rows);                       // that a notch goes through on this page, 1 unless it says so in each picture

void PageDone(uint32_t menu);                   // the page has been drawn

int TakeRows();                                 // of the wheel since the last call, up positive
void Work(X86Context& ctx, uint32_t viewport);  // once a frame, in a menu
void Forget();                                  // no menu

}  // namespace cursor
