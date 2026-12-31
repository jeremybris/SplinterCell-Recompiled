// The pause menu says whose game it is and how hard, and opens on what a data stick just brought. From Enhanced SC (MIT, (c) 2026
// Joshhhuaaa; EPCInGameMenu.uc; EPCConsole.uc, the page of the newest recon).
#include <string>

#include "common/enhanced.h"
#include "menu.h"
#include "profile_mode.h"
#include "script.h"

using namespace kernel;
using namespace menu_ui;
using script::Get;
using script::Ref;
using script::Set;

namespace {

enhanced::Option g_quick{"MENUS", "data_stick_view", "PAUSE OPENS NEW DATA", true};

void Page(script::Frame& f) {
    f.Original();
    const Ref info = Get<Ref>(script::Player(), "playerInfo"), canvas = f.Get<Ref>("Canvas");
    std::string name = Get<std::string>(info, "PlayerName");
    // the name of its files; the game's own pages leave the ending out too
    if (const std::string end = "_Profile"; name.size() > end.size() && name.ends_with(end)) name.resize(name.size() - end.size());
    if (!canvas || !info || name.empty()) return;
    X86Context& ctx = script::Context();
    script::Call(canvas, "SetOrigin", {0.0f, 0.0f});  // a page of the menu may have left its own
    script::Call(canvas, "SetClip", {640.0f, 480.0f});
    constexpr uint32_t kSmallFont = 0x2C;
    constexpr int kY = 393;
    W32(canvas + kFont, R32(canvas + kSmallFont));
    W32(canvas + kColor, R32(canvas + kDark));  // the colour of the menu's own text
    // the game's field knows no more than Hard
    const std::string how = profile_mode::Elite() ? "Elite" : Get<int>(info, "Difficulty") > 0 ? "Hard" : "Normal";
    Draw(ctx, canvas, 60, kY, GuestText(language::Text("Profile: ") + name));
    Draw(ctx, canvas, 375, kY, GuestText(language::Text("Difficulty: ") + language::Text(how)));
}
script::Hook g_main{"EGameMenuHUD.s_MainMenu.PostRender", Page};
script::Hook g_info{"EGameMenuHUD.s_GameInfo.PostRender", Page};
script::Hook g_inventory{"EGameMenuHUD.s_Inventory.PostRender", Page};

// ---- PAUSE OPENS NEW DATA

std::string Localized(Ref by, const char* section, const char* key) {
    return script::Call(by, "Localize", {section, key, "Localization\\HUD"}).Get<std::string>();
}

bool Announced(Ref pc) {  // the message that data was found is on the screen
    const Ref box = Get<Ref>(pc, "myHUD.CommunicationBox");
    const std::string signs[] = {Localized(pc, "Transmission", "ComputerPickup"), Localized(pc, "Transmission", "SatchelFind"), Localized(pc, "HUD", "Added")};
    for (const char* list : {"ConsoleList", "InventoryList"}) {
        Ref node = Get<Ref>(Get<Ref>(box, list), "FirstNode");
        for (int i = 0; node && i < 50; ++i, node = Get<Ref>(node, "NextNode")) {
            const std::string text = Get<std::string>(Get<Ref>(node, "Data"), "Data");
            for (const std::string& sign : signs)
                if (!sign.empty() && text.find(sign) != std::string::npos) return true;
        }
    }
    return false;
}

// the last line of the page DATA, and its number
Ref Newest(Ref pc, int& at) {
    Ref recon = 0, node = Get<Ref>(Get<Ref>(pc, "ReconList"), "FirstNode");
    at = -1;
    for (int i = 0; node && i < 500; ++i, node = Get<Ref>(node, "NextNode")) {
        recon = Get<Ref>(node, "Data");
        at = i;
    }
    return recon;
}

// Notes and goals are announced in the same words, so what came as data is remembered for half a minute. In its first
// seconds a level gives Sam data of its own
constexpr float kStart = 3, kRecent = 30;
Ref g_new = 0;
float g_when = 0;
script::OnLevel g_level{[](bool) { g_new = 0; }};
void Added(script::Frame& f) {
    f.Original();
    int at;
    g_when = Get<float>(script::Level(), "TimeSeconds");
    g_new = g_when < kStart ? 0 : Newest(f.self, at);
}
script::Hook g_text{"EPlayerController.AddReconText", Added};
script::Hook g_recon{"EPlayerController.AddRecon", Added};

script::Hook g_open{"EchelonMainHUD.s_GameMenu.BeginState", [](script::Frame& f) {
    const Ref pc = script::Player(), menu = Get<Ref>(f.self, "GameMenuHUD");
    const bool open = g_quick.On() && pc && menu && g_new && Get<bool>(pc, "bNewRecon") && Announced(pc);
    f.Original();
    if (!open) return;
    int at;
    const Ref recon = Newest(pc, at);
    if (recon != g_new || Get<float>(script::Level(), "TimeSeconds") - g_when > kRecent || Get<bool>(recon, "bIsRead")) return;
    // what the page does at 0x15A9AE for the button on a line of its list
    Set(menu, "TitleSectionGameInfo", 2);
    Set(menu, "bInsideSubMenu", true);
    Set(menu, "iIndexRecon", at);
    Set(menu, "tCurrentRecon", recon);
    Set(menu, "bReconSelected", true);
    Set(recon, "bIsRead", true);
}};

}  // namespace
