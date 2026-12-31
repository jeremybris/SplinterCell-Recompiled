#pragma once
#include <cstdint>

// Between the keyboard and mouse (pad_input.cpp, mouse.cpp) and what the game is showing (src/game/controls.cpp and the
// menus). The game's side says what is on the screen before each time it reads the pads, and takes what no pad can say.
namespace controls {

// What the player is doing, as far as the keys mean something else there
enum class View {
    Walk,      // the walking speed counts here and in Aim alone
    Aim,       // the slowest speed is faster: less does not move Sam at all
    Full,      // climbing, hanging and the rest: a move key pushes the stick all the way
    Lockpick,  // the move keys are the stick's diagonals
    BackOut,   // a gadget's camera, which FIRE leaves: Esc does too
    Keypad,    // the same, and the number keys press its buttons
    List,      // the quick inventory or the list of interactions: the move keys and the wheel go through it
    Menu,
    Typing,    // the page for a profile's name: keys are letters
};
// esc_resumes: the pause menu is at its tabs, where the pad's B does nothing. interacts: there is something to act on
void SetView(View view, bool esc_resumes, bool interacts);
View CurrentView();
void LevelBegan();  // for scripted input
int LevelsBegun();

// Game thread. Notches of the wheel for a list or a menu since the last call, up positive
int TakeWheel();
// A gadget's zoom takes the wheel from the walking speed while on, and gets its notches. Each has a claim of its own, to be renewed
// or given back every frame. A list or a menu on the screen goes first
enum class WheelFor { Scope, Binoculars, LaserMic };
int ClaimWheel(WheelFor who, bool on);
int TakeKeypad();    // the button of a keypad pressed since the last call, in the game's order (9 is *, 10 is 0, 11 is #), or -1
int TakeTyped();     // Typing: an upper case letter, digit or '_', '\b', '\r', 27, or 0 for none
bool TakeClick();    // the left button, pressed and let go in a menu since the last call
// The cursor in the window's client area and the area's size; false when it is not over the game or the game is in the
// background
bool Cursor(int& x, int& y, int& w, int& h);

bool KeyboardLast();  // the keyboard or the mouse was used after the controller

// The game's thread. The port's own actions, bindings::kPreviousGadget and those after it, on whatever keys they are:
// true once for each press while playing. Ask every frame, in a script::Tick for one, and one place alone for each action: a
// press that nobody takes within a quarter of a second is forgotten, so that it does not come true later
bool TakeAction(int target);
bool ActionHeld(int target);  // and while it is held down. Both false in a menu
void SetWalkingSpeed(int step);  // 1 to 5, the wheel goes on from there

// Any thread. A key or mouse button is down, or the script holds it; the wheel's two for a moment after a notch
bool KeyDown(int vk);

// From the window
void MouseUsed();
void Wheel(float notches);
void LeftButton(bool down);

}  // namespace controls
