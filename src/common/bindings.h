#pragma once
#include <cstdint>
#include <string>

// What the keyboard and the mouse do in play: a table of actions with two keys each, kept in settings.toml under [keys] and
// changed on the CONTROLS page of the F10 panel. The keys of the menus are fixed (pad_input.cpp).
// After SCDA-XBERecomp's core/input.cpp and app/menu.cpp (MIT, (c) 2026 TGP482, Joshhhuaaa).
namespace bindings {

// Key codes are Windows' virtual keys; Windows leaves these two free
enum : int { kWheelUp = 0x0E, kWheelDown = 0x0F };

// What an action presses: 0-7 the pad's analog buttons (A B X Y black white, left and right trigger), 8-15 its others by
// bit, 16-19 the left stick up, down, left, right, 20-23 the right stick, and the port's own from kFaster on. Those from
// kPreviousGadget on press nothing by themselves: the game's side asks for them with controls::TakeAction and ActionHeld
enum Target : int { kButtons = 8, kStart = kButtons + 4, kMove = 16, kLook = 20, kFaster = 24, kSlower, kTextures,
                    kPreviousGadget, kNextGadget, kWhistle, kHud, kScope, kStillCamera, kTargets };

struct Action {
    const char* id;
    const char* label;
    int target;
    int keys[2];
};
constexpr int kActions = 32;
const Action& Get(int action);      // the defaults are its keys
int Key(int action, int slot);      // as set now, 0 for none

// the key's name as the player's keyboard has it, empty for none; short enough for the game's prompts
std::string KeyName(int vk);
std::string KeyFor(int target);     // the first key of the action with that target
int KeyByName(const std::string& name);

bool Capturing();                   // the page waits for a key: nothing else may take it

void Load(const void* table);       // GameInfo::load and save
void Save(void* table);
void AddTab();                      // from GameInfo::init

}  // namespace bindings
