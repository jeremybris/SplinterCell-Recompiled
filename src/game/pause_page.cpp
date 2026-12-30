// The pause menu says whose game it is and how hard, and opens on what a data stick just brought. From Enhanced SC (MIT, (c) 2026
// Joshhhuaaa; EPCInGameMenu.uc; EPCConsole.uc, the page of the newest recon).
#include <string>

#include "common/enhanced.h"
#include "menu.h"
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
    const std::string name = Get<std::string>(info, "PlayerName");
    if (!canvas || !info || name.empty()) return;
    X86Context& ctx = script::Context();
    constexpr uint32_t kSmallFont = 0x2C;
    constexpr int kY = 393;
    W32(canvas + kFont, R32(canvas + kSmallFont));
    Virtual(ctx, canvas, kSetColor, {51, 51, 51, 255});
    Draw(ctx, canvas, 60, kY, GuestText("Profile: " + name));
    Draw(ctx, canvas, 375, kY, GuestText(std::string("Difficulty: ") + (Get<int>(info, "Difficulty") > 0 ? "Hard" : "Normal")));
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

script::Hook g_open{"EchelonMainHUD.s_GameMenu.BeginState", [](script::Frame& f) {
    const Ref pc = script::Player(), menu = Get<Ref>(f.self, "GameMenuHUD");
    const bool open = g_quick.On() && pc && menu && Get<bool>(pc, "bNewRecon") && Announced(pc);
    f.Original();
    if (!open) return;
    Ref recon = 0;
    int at = -1;
    Ref node = Get<Ref>(Get<Ref>(pc, "ReconList"), "FirstNode");
    for (int i = 0; node && i < 200; ++i, node = Get<Ref>(node, "NextNode")) {
        recon = Get<Ref>(node, "Data");
        at = i;
    }
    if (!recon || Get<bool>(recon, "bIsRead")) return;
    // what the page does at 0x15A9AE for the button on a line of its list
    Set(menu, "TitleSectionGameInfo", 2);
    Set(menu, "bInsideSubMenu", true);
    Set(menu, "iIndexRecon", at);
    Set(menu, "tCurrentRecon", recon);
    Set(menu, "bReconSelected", true);
    Set(recon, "bIsRead", true);
}};

}  // namespace
