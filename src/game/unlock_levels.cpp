// Every mission, or every level, on the page LEVELS: from Enhanced SC (MIT, (c) 2026 Joshhhuaaa), EPCInGameSaveLoadArea.uc and
// EPCSaveGameMenu.uc (LevelUnlock). Not for a profile made with Elite or Permadeath, as there.
//
// The game's own code can do both, for two secret names of a profile (0x167582). Here it is made to for the time that it works
// on the page, so nothing of it gets into the profile: with the option off the list is the old one again. Finishing a mission
// begun this way adds the next one to the profile's list, as always.
#include "common/enhanced.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
#include "profile_file.h"
#include "profile_mode.h"
#include "script.h"

using namespace kernel;

namespace {

enum { kOff, kMissions, kLevels };
enhanced::Option g_unlock{"GAMEPLAY", "unlock_levels", "UNLOCK LEVELS", {"OFF", "ALL MISSIONS", "ALL LEVELS"}, kOff};

constexpr uint32_t kController = 0x294, kInfo = 0x764, kSecret = 0x77C;  // bit 0 of it: every level
constexpr uint32_t kDone = 0x2E4, kList = 0x2E8, kStrings = 10;          // how many of the list count; its strings of 12 bytes
constexpr uint32_t kDiscLevels = 0x2D5E4C, kAllLevels = 0x2D5E54;        // with the menu; with downloaded ones

// the first maps of the ten missions, where the game has them
constexpr uint32_t kFirst[kStrings] = {0x2617AC, 0x261758, 0x2616CC, 0x261640, 0x2615EC, 0x261588, 0x2614F8, 0x26145C, 0x2613EC, 0x261338};

uint32_t Length(uint32_t text) {  // with the closing zero
    uint32_t n = 0;
    for (uint16_t c = 1; c && n < 100; ++n) std::memcpy(&c, HostPtr(text + 2 * n), 2);
    return n;
}

class Open {  // while it lasts
public:
    explicit Open(uint32_t menu) {
        controller_ = menu ? R32(menu + kController) : 0;
        info_ = controller_ ? R32(controller_ + kInfo) : 0;
        how_ = g_active || !info_ ? int(kOff) : g_unlock.Value();
        if (how_ == kOff) return;
        profile_file::Use(info_);
        if (profile_mode::Elite() || profile_mode::Permadeath()) how_ = kOff;
        if (how_ == kOff) return;
        g_active = this;
        Raise();
    }
    ~Open() {
        if (g_active != this) return;
        Lower();
        g_active = nullptr;
    }
    Open(const Open&) = delete;
    Open& operator=(const Open&) = delete;

    void Raise() {
        done_ = R32(info_ + kDone);
        secret_ = R32(controller_ + kSecret);
        if (how_ == kLevels) {
            W32(controller_ + kSecret, secret_ | 1);
            W32(info_ + kDone, R32(kDiscLevels) - 1);
            return;
        }
        W32(info_ + kDone, kStrings);
        for (uint32_t i = 0; i < kStrings; ++i) {
            const uint32_t at = info_ + kList + 12 * i;
            for (uint32_t k = 0; k < 3; ++k) list_[i][k] = R32(at + 4 * k);
            W32(at, kFirst[i]);
            W32(at + 4, Length(kFirst[i]));
            W32(at + 8, Length(kFirst[i]));
        }
    }
    void Lower() {
        W32(info_ + kDone, done_);
        W32(controller_ + kSecret, secret_);
        if (how_ == kMissions)
            for (uint32_t i = 0; i < kStrings; ++i)
                for (uint32_t k = 0; k < 3; ++k) W32(info_ + kList + 12 * i + 4 * k, list_[i][k]);
    }

    static Open* g_active;

private:
    uint32_t controller_ = 0, info_ = 0, done_ = 0, secret_ = 0;
    int how_ = kOff;
    uint32_t list_[kStrings][3];
};
Open* Open::g_active = nullptr;

void OnPage(script::Frame& f) {
    Open open(f.self);
    f.Original();
}
script::Hook g_begin{"EMainMenuHUD.s_LoadGame.BeginState", OnPage}, g_keys{"EMainMenuHUD.s_LoadGame.KeyEvent", OnPage},
    g_draw{"EMainMenuHUD.s_LoadGame.PostRender", OnPage}, g_tick{"EMainMenuHUD.s_LoadGame.Tick", OnPage};

// Where a profile is chosen, one that has nothing but the training starts that at once, unless there are downloaded levels:
// with levels unlocked it sees the page as well
script::Hook g_choose{"EMainMenuHUD.s_PlayerMenu.KeyEvent", [](script::Frame& f) {
    if (!g_unlock.On()) return f.Original();
    const uint32_t all = R32(kAllLevels);
    W32(kAllLevels, all + 1);
    f.Original();
    W32(kAllLevels, all);
}};

}  // namespace

// 0x16A429 (this = menu; no arguments) loads a checkpoint, and writes the profile if that is in the level that runs
X86_EXTERN_FUNC(__imp__sub_0016A429);
X86_FUNC(sub_0016A429) {
    if (Open::g_active) Open::g_active->Lower();
    __imp__sub_0016A429(ctx, base);
    if (Open::g_active) Open::g_active->Raise();
}
