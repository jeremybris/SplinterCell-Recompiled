// The box of messages and the countdown, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; ECommunicationBox.uc, StandardDisplay.Draw and
// ClearNPCTransmissions; EPlayerController.uc, SendTransmissionMessage; ETimer.uc, CriticalDelay; LambertWarnings.uc):
// - the bar behind OBJECTIVE stays inside the box;
// - a message that is still to be read does not come twice;
// - what the guards say goes when Lambert speaks, for the box has room for one of them only;
// - the countdown is red in its last 10 seconds, as the game's own code means it to be.
#include <string>
#include <vector>

#include "script.h"

using script::Get;
using script::Ref;
using script::Set;

namespace {

// ---- A message once

enum : int { kConsole = 1, kNpcs = 2, kInventory = 5, kHint = 6, kCommWarning = 8 };  // eTransmissionType

struct Said {
    std::string text;
    float time;
};
std::vector<Said> g_said;
float g_clear_at = -1;  // when the guards' lines go, in seconds of the level; below 0 for never
script::OnLevel g_level{[](bool) {
    g_said.clear();
    g_clear_at = -1;
}};

bool Holds(Ref list, const std::string& text) {
    Ref node = Get<Ref>(list, "FirstNode");
    for (int i = 0; node && i < 200; ++i, node = Get<Ref>(node, "NextNode"))
        if (Get<std::string>(Get<Ref>(node, "Data"), "Data") == text) return true;
    return false;
}

script::Hook g_send{"EPlayerController.SendTransmissionMessage", [](script::Frame& f) {
    const int type = f.Get<int>("eType");
    const char* list = type == kHint || type == kConsole ? "ConsoleList" : type == kNpcs ? "NPCList" : type == kInventory || type == kCommWarning ? "InventoryList" : nullptr;
    const Ref box = Get<Ref>(f.self, "myHUD.CommunicationBox");
    if (list && box) {
        const std::string text = f.Get<std::string>("TextData");
        const float now = Get<float>(script::Level(), "TimeSeconds");
        std::erase_if(g_said, [&](const Said& s) { return now - s.time > 1 || now < s.time; });
        for (const Said& s : g_said)
            if (s.text == text) return;
        if (Holds(Get<Ref>(box, list), text)) return;
        if (script::Has(box, "QueuedList") && Holds(Get<Ref>(box, "QueuedList"), text)) return;
        g_said.push_back({text, now});
    }
    f.Original();
}};

// ---- Room for Lambert

// What Lambert says about an alarm comes 5 seconds after the script starts

void ClearGuards() {
    const Ref box = Get<Ref>(script::Player(), "myHUD.CommunicationBox");
    if (!box) return;
    if (const Ref list = Get<Ref>(box, "NPCList")) {
        script::Call(list, "Clear");
        Set(box, "NPCNb", 0);
    }
    if (Get<int>(box, "CurrentTransmission") != kNpcs) return;
    Set(box, "CurrentTransmission", 0);
    Set(box, "CurrentOwner", Ref(0));
    Set(box, "bFree", true);
    script::GotoState(box, "idle");
}

// both in the place of DisableMessages(true, true), after which the guards add nothing
void LambertSoon(script::Frame& f) {
    script::Call(f.self, "DisableMessages", {true, true});
    g_clear_at = Get<float>(script::Level(), "TimeSeconds") + 4.9f;
}
void LambertNow(script::Frame& f) {
    script::Call(f.self, "DisableMessages", {true, true});
    ClearGuards();
}
script::Native g_soon{"LambertSoon", LambertSoon}, g_now{"LambertNow", LambertNow};

script::Tick g_tick{[](const script::Moment&) {
    if (g_clear_at < 0 || Get<float>(script::Level(), "TimeSeconds") < g_clear_at) return;
    g_clear_at = -1;
    ClearGuards();
}};

#define SPEAKS(number) " 61 00 1E f:5 16 65 7F 1B n:Localize 1F s:LambertWarnings 1F s:Speech_000" number "L"
#define SOON(number) {"LambertWarnings.Pattern", "1B n:DisableMessages 27 27 16" SPEAKS(number), "cpp:LambertSoon" SPEAKS(number)}
script::Patch g_first SOON("1"), g_second SOON("2"), g_third SOON("3"),
    g_last{"LambertWarnings.Pattern", "1B n:DisableMessages 27 27 16 1B n:PlayerMove", "cpp:LambertNow 1B n:PlayerMove"};

// ---- The bar behind OBJECTIVE: a point less in width and height

script::Patch g_bar{"ECommunicationBox.StandardDisplay.Draw", "1D i:338 2C 0F 16 2C 28 16 2C 0F 19 00", "1D i:338 2C 0E 16 2C 28 16 2C 0E 19 00"};

// ---- The countdown

script::Hook g_timer{"ETimer.PostRender", [](script::Frame& f) {
    if (Get<float>(f.self, "CriticalDelay") <= 0) Set(f.self, "CriticalDelay", 10.0f);
    f.Original();
}};

}  // namespace
