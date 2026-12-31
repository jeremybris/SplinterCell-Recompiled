#pragma once
#include <cstdint>
#include <string>

// The game's language. The USA disc has English and French: texts, voices, pictures of the loading screens and some films
namespace language {

enum : uint32_t { kEnglish, kFrench };

extern uint32_t setting;  // settings.toml: language

// What the player chose counts from the next start of the program on: that is each level, but not a save of the same level.
// The game asks the console for its language once then
void Start();           // after the settings are loaded
bool French();          // the game runs in French
uint32_t Console();     // the console's language, an XC_LANGUAGE id
void Row();             // LANGUAGE on the settings page
void Restore();         // its default

// A text the port adds to the game, in the game's language and its characters (Latin-1). One without a translation stays as it is
std::string Text(const std::string& english);

}  // namespace language
