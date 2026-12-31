// The training's tip for the pipe tells the player to raise Sam's legs with the crouch key, which lets go with CROUCH DROPS on
// (crouch_drop.cpp). Its other tips are true either way.
//
// From Enhanced SC (MIT, (c) 2026 Joshhhuaaa; P_0_0_2_Training_T2_Desc.uc, which has a second text for bCrouchDrop).
#include <string>

#include "crouch_drop.h"
#include "script.h"

namespace {

void Swap(std::string& s, const std::string& from, const std::string& to) {
    if (const size_t at = s.find(from); at != s.npos) s.replace(at, from.size(), to);
}

script::Hook g_tip{"EPattern.AddTrainingData", [](script::Frame& f) {
    constexpr int kJump = 1024, kCrouch = 2048;  // of the pad's picture
    if (!crouch_drop::On() || f.Get<int>("gpMask") != kCrouch) return f.Original();
    std::string tip = script::Call(f.self, "Localize", {"P_0_0_2_Training_T2_Desc", "Training_0017L", "Localization\\P_0_0_2_Training"}).Get<std::string>();
    if (f.Get<std::string>("Text") != tip) return f.Original();
    // the disc has English and French
    const std::string was = tip;
    Swap(tip, "Crouch (B) to bring Sam's legs up.", "Jump (Y) to bring Sam's legs up. Crouch (B) to lower them again, or to let go.");
    Swap(tip, "d'accroupissement (touche B).", "de saut (touche Y). La touche B baisse les jambes, ou l\xE2" "che prise.");
    if (tip != was) f.Set("Text", tip);
    f.Set("gpMask", kJump);
    f.Original();
}};

}  // namespace
