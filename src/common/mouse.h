#pragma once
#include <cstdint>

// The mouse and what the keyboard means just now. Windows' raw input; on Linux the runtime's window gives
// the counts (app::MouseLook).
namespace mouse {

extern uint32_t sensitivity;  // settings.toml: mouse_sensitivity in percent, 100 = 0.04 degrees a count
extern uint32_t vertical;     // mouse_sensitivity_vertical, aim_sensitivity and scope_sensitivity: percent of the above
extern uint32_t aim;
extern uint32_t scope;
extern bool invert_x, invert_y;  // mouse_invert_x, mouse_invert_y

void Start(void* hwnd);                    // window thread, the game window is up
bool Message(uint32_t msg, uintptr_t wp, intptr_t lp, intptr_t* result);  // window thread; true: taken
void Looked();                             // game thread, the player's look has run this frame: the game is in play
bool InPlay();                             // it ran within the last moments, so not a menu, a movie or a load
void Take(float& dx, float& dy);           // game thread: counts since the last call, right and down positive
void Add(float dx, float dy);              // counts from elsewhere (the input script)
// The cursor in the window's client area, and the area's size; false when it is elsewhere or the window is not in front.
// any: only the size is wanted, whatever window is in front
bool Cursor(int& x, int& y, int& w, int& h, bool any);

}  // namespace mouse
