// CROUCH DROPS: wherever Sam hangs, climbs or slides, the crouch key lets go and jump raises his legs (pipes hung from and the
// zipline), as on later consoles. The game has it the other way round.
//
// From Enhanced SC (MIT, (c) 2026 Joshhhuaaa; EPlayerController.uc, bCrouchDrop in the PlayerMove of each of these states).
// Here the two keys trade places while the game's own function looks at them.
#include "crouch_drop.h"

#include "common/enhanced.h"
#include "script.h"

namespace {

enhanced::Option g_drops{"CONTROLS", "crouch_drops", "CROUCH DROPS, JUMP RAISES LEGS", true};

struct Hanging {
    const char* move;
    const char* waits;  // while this is set the function returns before it looks at the keys
    bool legs;          // the crouch key raises the legs there
};
constexpr Hanging kStates[] = {
    {"EPlayerController.s_HandOverHand.PlayerMove", "bInTransition", true},
    {"EPlayerController.s_ZipLine.PlayerMove", nullptr, true},
    // either key lowers the legs there, and jump then lets go: now crouch lowers them, and a second press lets go
    {"EPlayerController.s_HandOverHandFeetUp.PlayerMove", "bInTransition", false},
    {"EPlayerController.s_HOHTargeting.PlayerMove", "bInTransition", false},
    {"EPlayerController.s_Pipe.PlayerMove", "m_SMInTrans", false},
    {"EPlayerController.s_PipeSlideDown.PlayerMove", "bInTransition", false},
    {"EPlayerController.s_Pole.PlayerMove", "bInTransition", false},
    {"EPlayerController.s_PoleSlideDown.PlayerMove", "bInTransition", false},
    {"EPlayerController.s_NarrowLadder.PlayerMove", "m_SMInTrans", false},
    {"EPlayerController.s_NarrowLadderSlideDown.PlayerMove", "bInTransition", false},
    {"EPlayerController.s_Fence.PlayerMove", "bInTransition", false},
    {"EPlayerController.s_Ledge.PlayerMove", "bInTransition", false},
    {"EPlayerController.s_Split.PlayerMove", "bInTransition", false},
};
constexpr int kFeetUp = 2, kFence = 10;

template <int I>
void Move(script::Frame& f) {
    if (!g_drops.On()) return f.Original();
    const Hanging& h = kStates[I];
    const bool jump = script::Get<bool>(f.self, "bPressedJump");
    const int duck = script::Get<int>(f.self, "bDuck");
    if (h.waits && script::Get<bool>(f.self, h.waits)) {
        script::Set(f.self, "bPressedJump", false);
        f.Original();
        script::Set(f.self, "bPressedJump", jump);
        return;
    }
    script::Set(f.self, "bPressedJump", I != kFeetUp && duck > 0);
    script::Set(f.self, "bDuck", I == kFeetUp ? duck : h.legs && jump ? 1 : 0);
    f.Original();
    // both have done what they do, and what comes next is not to take them again
    script::Set(f.self, "bPressedJump", false);
    // but on a fence nobody looked if he still hangs there: movement_fixes.cpp has him hang still first
    script::Set(f.self, "bDuck", I == kFence && f.In("s_Fence") ? duck : 0);
}

script::Hook g_hooks[] = {
    {kStates[0].move, Move<0>},   {kStates[1].move, Move<1>}, {kStates[2].move, Move<2>},   {kStates[3].move, Move<3>},
    {kStates[4].move, Move<4>},   {kStates[5].move, Move<5>}, {kStates[6].move, Move<6>},   {kStates[7].move, Move<7>},
    {kStates[8].move, Move<8>},   {kStates[9].move, Move<9>}, {kStates[10].move, Move<10>}, {kStates[11].move, Move<11>},
    {kStates[12].move, Move<12>},
};
static_assert(sizeof(g_hooks) / sizeof(g_hooks[0]) == sizeof(kStates) / sizeof(kStates[0]));

}  // namespace

bool crouch_drop::On() { return g_drops.On(); }
