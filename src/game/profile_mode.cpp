// Elite difficulty and Permadeath as something a profile is made with, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa):
// EPCCreatePlayerArea.uc and EPCPlayerMenu.uc, which have two boxes to tick on the page for a new profile.
//
// Here the option NEW PROFILES says which rules a profile gets that is made while it is so set; the page shows them, and
// Permadeath asks before it makes one. They stand in the profile's own .esc, never in the game's file, and nothing gives them to a
// profile that is there already. If the .esc is lost the profile is an ordinary one, on Hard if it was Elite.
#include "profile_mode.h"

#include "common/enhanced.h"
#include "core/log.h"
#include "menu.h"
#include "profile_file.h"
#include "script.h"

using namespace kernel;
using namespace menu_ui;

namespace {

enum Rules { kStandard, kElite, kPermadeath, kBoth };
enhanced::Option g_rules{"DIFFICULTY", "new_profile_rules", "NEW PROFILES", {"STANDARD", "ELITE", "PERMADEATH", "ELITE, PERMADEATH"}, kStandard};

// the page of a profile, of a menu
constexpr uint32_t kController = 0x294;
constexpr uint32_t kRow = 0x2D0, kSaveRow = 3;
constexpr uint32_t kNew = 0x3C8;                         // 0x80: a profile is being made
constexpr uint32_t kDraft = 0x3CC;                       // its information
constexpr uint32_t kState = 0x3D0;                       // 0x40: it is to be written; 0x10 and 0x2000: boxes
constexpr uint32_t kBox = 0x37C, kAnswer = 0x384;
constexpr uint32_t kDifficulty = 0x298;

bool g_asking = false;

std::string Text(uint32_t at) {  // of a string of the engine's
    std::string s;
    uint32_t p = R32(at + 4) ? R32(at) : 0;
    for (uint16_t c; p && s.size() < 100 && (c = R16(p)); p += 2) s += c < 256 ? char(c) : '?';
    return s;
}

bool Making(uint32_t menu) { return (R32(menu + kNew) & 0x80) && R32(menu + kDraft); }

void Paint(X86Context& ctx, uint32_t menu, uint32_t canvas) {
    const char* const names[] = {"", "Rules: Elite", "Rules: Permadeath", "Rules: Elite and Permadeath"};
    const uint32_t font = R32(canvas + kFont), colour = R32(canvas + kColor);
    W32(canvas + kFont, R32(canvas + 0x2C));  // the font of the page's values
    W32(canvas + kColor, R32(canvas + kDark));
    const int w = TextWidth(ctx, canvas, GuestText(names[g_rules.Value()]));
    Draw(ctx, canvas, 320 - w / 2, 263, GuestText(names[g_rules.Value()]));
    W32(canvas + kFont, font);
    W32(canvas + kColor, colour);
    (void)menu;
}

uint32_t Question() {
    static const std::string kText = language::Text("Permadeath: a mission failed after the training ends this profile's progress. Its checkpoints go too. Make it?");
    static const uint32_t at = [] {
        const uint32_t p = mem::AllocSystem(uint32_t(2 * kText.size() + 2));
        for (uint32_t i = 0; i <= kText.size(); ++i) {
            const uint16_t c = uint8_t(kText[i]);
            std::memcpy(HostPtr(p + 2 * i), &c, 2);
        }
        return p;
    }();
    return at;
}

}  // namespace

namespace profile_mode {
static int Mode() {  // a damaged file makes no profile stricter
    const int mode = profile_file::Number("mode");
    return mode >= kStandard && mode <= kBoth ? mode : int(kStandard);
}
bool Elite() { return Mode() & kElite; }
bool Permadeath() { return Mode() & kPermadeath; }
}  // namespace profile_mode

// 0x168CB5 (this = menu; key, event, seconds; ret 12) gets the page's keys
X86_EXTERN_FUNC(__imp__sub_00168CB5);
X86_FUNC(sub_00168CB5) {
    const uint32_t menu = ctx.ecx, key = R32(ctx.esp + 4), event = R32(ctx.esp + 8);
    const bool boxes = (R32(menu + kState) & 0x2010) || (R32(menu + kBox) & 1);
    if (!Making(menu) || boxes) {
        g_asking = false;
        return __imp__sub_00168CB5(ctx, base);
    }
    if (g_asking) {
        const bool leave = event == kRelease && (key == kB || key == kBack);
        // the game's own handler of a YES / NO box: 0 for YES, 1 for NO, 6 for neither yet
        const uint32_t answer = leave ? 1 : This(ctx, 0x16F005, menu, {0, key, event, R32(ctx.esp + 12)});
        if (leave) Sound(ctx, menu, kSelectSound, 3);
        if (answer <= 1) g_asking = false;
        if (answer != 0) return Return(ctx, 1, 3);
        // YES: as if A had been let go on SAVE
        W32(ctx.esp + 4, kA);
        W32(ctx.esp + 8, kRelease);
    } else if (event == kRelease && (key == kA || key == kStart) && R32(menu + kRow) == kSaveRow && (g_rules.Value() & kPermadeath)) {
        g_asking = true;
        W32(menu + kAnswer, 1);  // NO
        Sound(ctx, menu, kSelectSound, 3);
        return Return(ctx, 1, 3);
    }
    if ((g_rules.Value() & kElite) && R32(ctx.esp + 8) == kRelease && (R32(ctx.esp + 4) == kA || R32(ctx.esp + 4) == kStart) && R32(menu + kRow) == kSaveRow)
        W32(R32(menu + kDraft) + kDifficulty, 1);  // Elite is more than Hard
    __imp__sub_00168CB5(ctx, base);
}

// draws the page's lines, 0x16908C; the question goes over them
static script::Hook g_draw{"EMainMenuHUD.s_PlayerSettings.PostRender", [](script::Frame& f) {
    f.Original();
    const uint32_t menu = f.self, canvas = f.Get<script::Ref>("Canvas");
    if (!canvas || !Making(menu)) return;
    X86Context& ctx = script::Context();
    if (g_rules.Value() != kStandard) Paint(ctx, menu, canvas);
    if (!g_asking) return;
    This(ctx, 0x16E3B2, menu, {canvas, 0x3C, 0x58, 0x208, 0xFE});  // darkens the page
    // canvas, kind (0: YES / NO), text, two switches, a title's switch, and the title: an empty string
    This(ctx, 0x172D6E, menu, {canvas, 0, Question(), 0, 0, 0, 0, 0, 0});
}};

// the players the menu knows, a list whose nodes hold them: which of them has this name?
static uint32_t InfoOf(uint32_t menu, const std::string& name) {
    constexpr uint32_t kPlayers = 0x424, kFirst = 0x2C, kNext = 0x30, kName = 0x288;
    const uint32_t players = R32(R32(menu + kController) + kPlayers);
    for (uint32_t p = players ? R32(players + kFirst) : 0, i = 0; p && i < 100; p = R32(p + kNext), ++i)
        if (const uint32_t info = R32(p + kFirst); info && Text(info + kName) == name) return info;
    return 0;
}

// 0x164E84 (this = menu; ret 8) writes the profile: a new one with 0x40 in kState, which it clears. The list has it then, unless
// it could not be written
X86_EXTERN_FUNC(__imp__sub_00164E84);
X86_FUNC(sub_00164E84) {
    const uint32_t menu = ctx.ecx, draft = R32(menu + kDraft);
    const bool made = (R32(menu + kState) & 0x40) && draft;
    const std::string name = made ? Text(draft + 0x288) + "_Profile" : std::string();
    const bool there = made && InfoOf(menu, name);
    __imp__sub_00164E84(ctx, base);
    const uint32_t result = ctx.eax, info = made && !there ? InfoOf(menu, name) : 0;
    if (!info) return;
    profile_file::Use(info);
    profile_file::Fresh();  // nothing of an old one with the same name
    if (g_rules.Value() != kStandard) {
        profile_file::Set("mode", g_rules.Value());
        if (!profile_file::Save()) LOGE("profile: made without its rules");
    }
    LOGR("profile: made with rules %d, %s", g_rules.Value(), profile_file::Stem().string().c_str());
    ctx.eax = result;
}
