// The mission's statistics and its two ratings. Counted in mission_stats.cpp, shown by stats_screen.cpp.
#pragma once
#include <cstdint>
#include <string>

#include "common/enhanced.h"
#include "script.h"

namespace stats {

extern enhanced::Option mode;  // whether it is shown, and with which rating

enum Counter {
    kIdentified, kBodyFound, kAlarm,
    kEnemyKO, kEnemyKORequired, kEnemyInjured, kEnemyKilled, kEnemyKilledRequired,
    kCivilianKO, kCivilianKORequired, kCivilianInjured, kCivilianKilled, kCivilianKilledRequired,
    kBullets, kLights, kObjects, kLocksPicked, kLocksDestroyed, kMedkits, kInterrogated,
    kCounters
};

constexpr int kAchievements = 60;

struct Record {  // plain numbers: kept with the saves and from one part of a mission to the next
    int32_t count[kCounters] = {};
    float seconds = 0;
    uint8_t started = 0;
    uint8_t skipped = 0;   // not played from the mission's first part: nothing of it is recorded
    uint8_t complete = 0;  // counts no more
    uint8_t cheated = 0;
    uint8_t main_gun = 0, main_gun_other = 0;  // the SC-20K was fired, its launcher was
    uint8_t reserved[2] = {};
    uint8_t pending[kAchievements] = {};  // what the achievements gained, theirs once the mission is complete
};

Record& Now();
void Add(Counter what, int by = 1);
int Ghost(const Record& r);
int Stealth(const Record& r);

struct Npc {  // what is known of one of the others, with the saves
    uint8_t block = 0;       // is no loss when he sees Sam
    uint8_t found = 0;       // is no loss when he is found
    uint8_t may_ko = 0, may_kill = 0;  // the mission asks for it
    uint8_t not_counted = 0;
    uint8_t injured = 0, knocked = 0, dead = 0;
    uint8_t interrogated = 0, inert = 0, shocked = 0, reserved = 0;
};
Npc& Of(script::Ref pawn);

bool Enemy(script::Ref pawn);        // or else a civilian
bool BySam(script::Ref instigator);  // he, or a turret he turned against the others
bool TurretFires();                  // such a one, at this moment

// the missions, 0 the training to 9 the palace
constexpr int kMissions = 10;
int Mission(const std::string& map);  // -1 for no level of the game
int Part(const std::string& map);     // from 0
bool LastPart(const std::string& map);
const char* MissionName(int mission);

// did this level begin by going on from the part before it?
bool WentOn();

struct WhenComplete {  // static objects; after the best values are kept, not for a mission of which nothing is recorded
    WhenComplete(void (*run)(Record& r, int mission));
};

}  // namespace stats
