// What the additions remember for one profile: <profile>.esc beside the profile's own file, lines of key=value. The game's own
// files are never written here, so a profile and its checkpoints stay as good without the port's additions.
// On the game's thread. Without a profile, as in a level started for testing, it lasts until the program ends.
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>

namespace profile_file {

std::string Get(const std::string& key, const std::string& none = {});
int Number(const std::string& key, int none = 0);
void Set(const std::string& key, const std::string& value);  // an empty value takes the key out
void Set(const std::string& key, int value);
bool Save();  // false: not on the disk

// the profile whose information (EPlayerInfo) this is, from now on; 0 for the one that plays
void Use(uint32_t info);
void Fresh();                  // the profile was just made: nothing is known of it, whatever a file there says
std::filesystem::path Stem();  // the profile's files without the ending, empty without a profile

// what the level was started with, PLAYERNAME= and more. The game clears it after the level's first moment
std::string LevelOptions();

}  // namespace profile_file
