// The levels' own scripts ("patterns", one class for each scene) and the ways to put them right. Game thread, as script.h
#pragma once
#include <string>

#include "script.h"

namespace level_fix {

using script::Ref;

Ref Named(const char* class_name, const char* name);  // the actor of that name, 0 when it is gone
Ref PawnOf(Ref pattern, int i);                       // of its Characters[i]
bool Down(Ref pawn);                                  // dead, unconscious or not there at all
bool Dead(Ref pawn);                                  // dead or not there

// where in the code of state Pattern it is, as in SC_SCRIPT_DUMP; -1 while it does nothing
int CodeAt(Ref pattern);

bool OnMap(const char* name);

Ref Goal(const char* id);  // its ENote on the player's list, 0 when it is not on it
bool GoalDone(const char* id);

void Jump(Ref pattern, const char* label);  // as an event of the level would

// before a scene is told from outside to go to a label: by a volume, by another scene or by what happened to one of its people.
// true to keep it from going there. label nullptr is every one
struct OnJump {
    OnJump(const char* pattern, const char* label, bool (*run)(Ref pattern));
};

// A label that comes while the scene is still at code before until waits for the scene's end, where it would have cut a
// speech off and left the speech box taken for good
struct Wait {
    const char *pattern, *label;
    int until;
    Wait(const char* pattern, const char* label, int until);
};

}  // namespace level_fix
