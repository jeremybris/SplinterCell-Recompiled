// The latest checkpoint, kept for good. In a mission the game asks at a checkpoint which of three slots to save into, and
// forgets the checkpoint on CANCEL; in the training it saves without asking, but into a file on the cache drive that only
// the running level goes back to. Here every checkpoint is also copied beside the profile's slots, over the one before,
// and LOAD CHECK POINT lists it below them.
//
// SAVEGAME FILENAME=TEMP is the training's own command: the engine writes z:\TempSave.sav, signed like any other save. It is
// given after a mission's question too, once that has closed and the level runs again.
//
// Files, with the slots: <profile>.sg4 the save, <profile>.ck4 its map and its line in the list.
#include <cctype>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "core/log.h"
#include "cursor.h"
#include "menu.h"
#include "script.h"

using namespace kernel;
using namespace menu_ui;
namespace fs = std::filesystem;

namespace {

// a string of the engine's: its text, its length with the closing zero, and what it has room for
constexpr uint32_t kStringSize = 12;

// a player's information, also in every save
constexpr uint32_t kName = 0x288, kLabels = 0x29C, kMaps = 0x2C0, kUnlocked = 0x2E4, kFolder = 0x384;
// the player's controller, and a menu's way to it
constexpr uint32_t kInfo = 0x764, kController = 0x294;

constexpr uint32_t kMenuTable = 0x282930;  // the functions of the menu's class

// the page LOAD CHECK POINT, of a menu
constexpr uint32_t kChosen = 0x3D4, kChosenRow = 0x3D8;  // the line; its place in the box
constexpr uint32_t kPage = 0x3DC;                        // bit 0: the tab LEVELS, bits 1 and 2: loading, a box about it
constexpr uint32_t kBox = 0x37C;                         // bit 0: the question before loading
constexpr uint32_t kSlots = 3, kLatest = 3;              // the game's lines, and ours after them

constexpr uint32_t kSlotFormat = 0x283DF8;               // "%s%s.sg%d"
constexpr uint32_t kHud = 0x261DCC, kHudFile = 0x280528;  // "HUD", "Localization\HUD"
constexpr uint32_t kLogDevice = 0x2B1508;                // *GLog

struct Latest {
    bool there = false;
    std::string map, label;
} g_latest;

bool g_reached = false;       // a mission's checkpoint, not saved here yet
int g_quiet = 0;              // frames since the game's pages for saving were last drawn
bool g_loaded = false;        // the latest checkpoint was just loaded
bool g_choosing = false;      // a profile is being chosen
uint32_t g_raised = 0;        // the information whose kUnlocked is raised for a moment

std::string Text(uint32_t p) {  // Latin-1, which the game's font has
    std::string s;
    for (uint16_t c; p && s.size() < 260; p += 2) {
        std::memcpy(&c, HostPtr(p), 2);
        if (!c) break;
        s += c < 256 ? char(c) : '?';
    }
    return s;
}
std::string String(uint32_t at) { return R32(at + 4) ? Text(R32(at)) : std::string(); }

std::string Lower(std::string s) {
    for (char& c : s) c = char(std::tolower(uint8_t(c)));
    return s;
}
bool EndsWith(const std::string& s, const std::string& end) {
    return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
}

// a string of the engine's that it only reads, its text at a place of our own
void Fill(uint32_t (&string)[3], uint32_t text, uint32_t max, const std::string& s) {
    const uint32_t n = std::min<uint32_t>(uint32_t(s.size()), max - 1);
    for (uint32_t i = 0; i <= n; ++i) {
        const uint16_t c = i < n ? uint8_t(s[i]) : 0;
        std::memcpy(HostPtr(text + 2 * i), &c, 2);
    }
    string[0] = text;
    string[1] = string[2] = n + 1;
}

// the profile's files on this computer, without the ending; empty without a profile
fs::path Files(uint32_t info) {
    if (!info) return {};
    const std::string folder = String(info + kFolder), name = String(info + kName);
    if (folder.empty() || name.empty()) return {};
    return ResolvePath("\\??\\" + folder + name, 0);
}
fs::path With(fs::path p, const char* ending) { return p += ending; }

void Find(uint32_t info) {
    g_latest = {};
    const fs::path files = Files(info);
    std::error_code ec;
    if (files.empty() || !fs::is_regular_file(With(files, ".sg4"), ec)) return;
    std::ifstream in(With(files, ".ck4"), std::ios::binary);
    g_latest.there = std::getline(in, g_latest.map) && std::getline(in, g_latest.label) && !g_latest.map.empty();
}

uint32_t LevelInfo(uint32_t engine) {  // the first actor of the level that runs
    const uint32_t level = R32(engine + 0x13C);
    return level && R32(level + 0x30) ? R32(R32(level + 0x2C)) : 0;
}
uint32_t Player(uint32_t engine) {  // the controller of the one who plays, through the client's first viewport
    const uint32_t client = R32(engine + 0x48);
    return client && R32(client + 0x34) ? R32(R32(R32(client + 0x30)) + 0x34) : 0;
}

std::string MapName(uint32_t actor) {  // 1_1_0Tbilisi
    std::string s = String(R32(actor + 0x60) + 0x5C);
    if (const size_t slash = s.find_last_of("\\/"); slash != std::string::npos) s.erase(0, slash + 1);
    return s.substr(0, s.find('.'));
}

// the game just wrote its temporary save: keep it
void Keep(X86Context& ctx, uint32_t engine, const std::string& path) {
    const uint32_t player = Player(engine);
    const fs::path files = Files(player ? R32(player + kInfo) : 0);
    if (files.empty()) return;  // a level started for testing has no profile
    const fs::path from = ResolvePath("\\??\\" + path, 0);
    const std::string map = MapName(LevelInfo(engine));
    if (Lower(map) == "menu") return;  // no level to go back to
    // the slots' label: the map's name in the game's language, the date and the time, which the game takes as UTC
    const uint32_t key = GuestRaw(map);
    std::string label = Text(CallGuest(ctx, 0x3F490, {kHud, key, kHudFile, 0, 0}));
    if (label.empty()) label = map;
    const std::time_t now = std::time(nullptr);
    char date[40];
    std::strftime(date, sizeof(date), " (%Y-%m-%d  %H-%M)", std::gmtime(&now));
    label += date;

    // whole new files take the old ones' place, so that a crash or a full disk cannot spoil the checkpoint there is
    std::error_code ec;
    const fs::path save = With(files, ".sg4"), about = With(files, ".ck4"), save_new = With(files, ".sg4.new"), about_new = With(files, ".ck4.new");
    fs::copy_file(from, save_new, fs::copy_options::overwrite_existing, ec);
    if (!ec) {
        std::ofstream out(about_new, std::ios::binary);
        out << map << '\n' << label << '\n';
        out.close();
        if (!out) ec = std::make_error_code(std::errc::io_error);
    }
    if (!ec) fs::rename(save_new, save, ec);
    if (!ec) fs::rename(about_new, about, ec);
    if (ec) {
        LOGE("checkpoint: not kept, %s", ec.message().c_str());
        std::error_code ignored;
        fs::remove(save_new, ignored);
        fs::remove(about_new, ignored);
        return;
    }
    script::engine::Saved(save);
    LOGR("checkpoint: kept %s", label.c_str());
}

// ---- The page LOAD CHECK POINT ---------------------------------------------------------------------------------------

uint32_t Info(uint32_t menu) { return R32(R32(menu + kController) + kInfo); }
bool OnSaves(uint32_t menu) { return !(R32(menu + kPage) & 1); }
bool InList(uint32_t menu) { return R32(R32(R32(R32(menu + 0x554) + 0x2DC) + 0x3B0) + 0x57C) & 1; }  // not on the tabs

// While the game's code works on the page with our line chosen, that line stands in for the third slot.
class StandIn;
StandIn* g_standing_in = nullptr;

class StandIn {
public:
    explicit StandIn(uint32_t menu) : menu_(menu), info_(Info(menu)) {
        if (g_standing_in || !g_latest.there || !OnSaves(menu) || R32(menu + kChosen) != kLatest) return;
        static const uint32_t text = mem::AllocSystem(2 * 2 * kMax);
        Fill(label_, text, kMax, g_latest.label);
        Fill(map_, text + 2 * kMax, kMax, g_latest.map);
        g_standing_in = this;
        Swap();
    }
    ~StandIn() {
        if (g_standing_in != this) return;
        Swap();
        g_standing_in = nullptr;
    }
    StandIn(const StandIn&) = delete;
    StandIn& operator=(const StandIn&) = delete;

    void Swap() {
        constexpr uint32_t kThird = (kSlots - 1) * kStringSize;
        for (uint32_t i = 0; i < 3; ++i) {
            const uint32_t label = info_ + kLabels + kThird + 4 * i, map = info_ + kMaps + kThird + 4 * i;
            const uint32_t l = R32(label), m = R32(map);
            W32(label, label_[i]);
            W32(map, map_[i]);
            label_[i] = l;
            map_[i] = m;
        }
        lent_ = !lent_;
        // unless the game has just left the list
        const uint32_t from = lent_ ? kLatest : kSlots - 1;
        if (R32(menu_ + kChosen) == from) W32(menu_ + kChosen, lent_ ? kSlots - 1 : kLatest);
    }

private:
    static constexpr uint32_t kMax = 100;
    uint32_t menu_, info_;
    bool lent_ = false;
    uint32_t label_[3], map_[3];  // the strings that are not in the profile now
};

void Unraise() {
    if (g_raised) W32(g_raised + kUnlocked, 1);
    g_raised = 0;
}

}  // namespace

// ---- Saving ----------------------------------------------------------------------------------------------------------

// The pages a mission's checkpoint goes through, both (this = menu; ret 8), drawn every frame: 0x16B47D asks for a slot,
// 0x16C78C follows once one is saved.
X86_EXTERN_FUNC(__imp__sub_0016B47D);
X86_FUNC(sub_0016B47D) {
    g_reached = true;
    g_quiet = 0;
    __imp__sub_0016B47D(ctx, base);
}
X86_EXTERN_FUNC(__imp__sub_0016C78C);
X86_FUNC(sub_0016C78C) {
    g_quiet = 0;
    __imp__sub_0016C78C(ctx, base);
}

// 0x84380, the engine's SaveGame (this = engine; path; ret 4): 1 if the file was written and signed
X86_EXTERN_FUNC(__imp__sub_00084380);
X86_FUNC(sub_00084380) {
    const uint32_t engine = ctx.ecx;
    const std::string path = Text(R32(ctx.esp + 4));
    __imp__sub_00084380(ctx, base);
    if (!ctx.eax) return LOGE("checkpoint: the game could not save %s", path.c_str());
    const uint32_t result = ctx.eax;
    script::engine::Saved(ResolvePath("\\??\\" + path, 0));
    if (EndsWith(Lower(path), "\\tempsave.sav")) Keep(ctx, engine, path);
    ctx.eax = result;
}

// 0x81350, the engine's LoadGame (this = engine; path; ret 4): 1 if the level is now as saved
X86_EXTERN_FUNC(__imp__sub_00081350);
X86_FUNC(sub_00081350) {
    const std::string path = Text(R32(ctx.esp + 4));
    script::engine::Loading(ResolvePath("\\??\\" + path, 0));
    __imp__sub_00081350(ctx, base);
    LOGR("checkpoint: %s %s", path.c_str(), ctx.eax ? "loaded" : "did not load");
    if (!ctx.eax) return;
    script::engine::Loaded();
    g_reached = false;
    g_loaded = EndsWith(Lower(path), ".sg4");
}

// 0x80E30, the engine's Tick (this = engine; seconds; ret 4)
X86_EXTERN_FUNC(__imp__sub_00080E30);
X86_FUNC(sub_00080E30) {
    constexpr int kFramesAfter = 5;
    const uint32_t engine = ctx.ecx;
    float seconds;
    std::memcpy(&seconds, HostPtr(ctx.esp + 4), 4);
    if (g_loaded) {
        // The save brought the profile back as it was then. After a slot's save the game's page 0x16C78C reads the profile
        // again by 0x16C44B (this = menu; name, a string by value; ret 12), or it would write back an old list of slots.
        g_loaded = false;
        const uint32_t level = R32(engine + 0x13C), player = Player(engine);
        const uint32_t actors = R32(level + 0x2C), count = R32(level + 0x30);
        uint32_t menu = 0;
        for (uint32_t i = 0; i < count && !menu; ++i) {
            const uint32_t actor = R32(actors + 4 * i);
            if (actor && R32(actor) == kMenuTable && R32(actor + kController) == player) menu = actor;
        }
        if (menu && R32(player + kInfo)) {
            static const uint32_t name = mem::AllocSystem(kStringSize);
            This(ctx, 0x11640, name, {R32(player + kInfo) + kName});  // a copy, which the function frees
            This(ctx, 0x16C44B, menu, {R32(name), R32(name + 4), R32(name + 8)});
        } else {
            LOGE("checkpoint: no menu to read the profile with");
        }
        ctx.ecx = engine;
    }
    if (g_reached && ++g_quiet > kFramesAfter) {
        g_reached = false;
        // the engine's command line, as the training's script uses it (this = engine + 0x2C; command, output; ret 8)
        This(ctx, 0x80770, engine + 0x2C, {GuestRaw("SAVEGAME FILENAME=TEMP"), R32(kLogDevice)});
    }
    script::engine::Running(ctx, engine, seconds);
    ctx.ecx = engine;
    __imp__sub_00080E30(ctx, base);
}

// 0x174FB1, the library's XFindClose (handle; ret 4). 0x16C44B hands it the -1 of a search that found no profile at all, and
// it read there
X86_EXTERN_FUNC(__imp__sub_00174FB1);
X86_FUNC(sub_00174FB1) {
    if (R32(ctx.esp + 4) == 0xFFFFFFFF) return Return(ctx, 0, 1);
    __imp__sub_00174FB1(ctx, base);
}

// ---- Loading ---------------------------------------------------------------------------------------------------------

// 0x1681D4 (this = menu; key, event, seconds; ret 12) gets the keys where a profile is chosen. A profile with no save that
// has not finished the training starts that at once. With a checkpoint it is to see LOAD CHECK POINT, as any other: for the
// moment of that choice, after 0x167582 (this = menu; name, a string by value; ret 12), it has one level more.
X86_EXTERN_FUNC(__imp__sub_00167582);
X86_FUNC(sub_00167582) {
    const uint32_t menu = ctx.ecx;
    __imp__sub_00167582(ctx, base);
    if (!g_choosing) return;
    const uint32_t info = Info(menu);
    Find(info);
    if (!g_latest.there || R32(info + kUnlocked) != 1) return;
    W32(info + kUnlocked, 2);
    g_raised = info;
}
X86_EXTERN_FUNC(__imp__sub_001681D4);
X86_FUNC(sub_001681D4) {
    g_choosing = true;
    __imp__sub_001681D4(ctx, base);
    g_choosing = false;
    Unraise();
}

// 0x1696F3 (this = menu; ret 8): the page opens, on the tab LEVELS if there is no save
X86_EXTERN_FUNC(__imp__sub_001696F3);
X86_FUNC(sub_001696F3) {
    const uint32_t menu = ctx.ecx;
    Unraise();
    Find(Info(menu));
    __imp__sub_001696F3(ctx, base);
    if (g_latest.there) W32(menu + kPage, R32(menu + kPage) & ~1u);
}

// 0x167767 (this = menu) finds the newest save, which is chosen first
X86_EXTERN_FUNC(__imp__sub_00167767);
X86_FUNC(sub_00167767) {
    __imp__sub_00167767(ctx, base);
    if (g_latest.there) ctx.eax = kLatest;
}

// 0x16B73D (this = menu; key, event, seconds; ret 12) gets the page's keys
X86_EXTERN_FUNC(__imp__sub_0016B73D);
X86_FUNC(sub_0016B73D) {
    const uint32_t menu = ctx.ecx, key = R32(ctx.esp + 4), event = R32(ctx.esp + 8), chosen = R32(menu + kChosen);
    if (g_latest.there && OnSaves(menu) && !(R32(menu + kPage) & 6) && !(R32(menu + kBox) & 1) && InList(menu) &&
        (event == kPress || event == kRepeat)) {
        const uint32_t to = key == kDown && chosen == kSlots - 1 ? kLatest : key == kUp && chosen == kLatest ? kSlots - 1 : chosen;
        if (to != chosen) {
            W32(menu + kChosen, to);
            W32(menu + kChosenRow, to);
            Sound(ctx, menu, kMoveSound, 3);
        }
        if (to != chosen || chosen == kLatest) return Return(ctx, 1, 3);
    }
    StandIn line(menu);
    __imp__sub_0016B73D(ctx, base);
}

// 0x16CA24 (this = menu; ret 8) draws the page, and loads once the word LOADING has been seen
X86_EXTERN_FUNC(__imp__sub_0016CA24);
X86_FUNC(sub_0016CA24) {
    StandIn line(ctx.ecx);
    __imp__sub_0016CA24(ctx, base);
}

// 0x3FD40, the engine's string from a format (out, format, ...; the caller cleans up): the slot's file, the fourth for ours
X86_EXTERN_FUNC(__imp__sub_0003FD40);
X86_FUNC(sub_0003FD40) {
    if (g_standing_in && R32(ctx.esp + 8) == kSlotFormat) W32(ctx.esp + 20, kLatest + 1);
    __imp__sub_0003FD40(ctx, base);
}

// 0x172A42 (this = menu; no arguments) writes the profile to the disk, also just before a load within the level: with the
// slots as they are
X86_EXTERN_FUNC(__imp__sub_00172A42);
X86_FUNC(sub_00172A42) {
    if (g_standing_in) g_standing_in->Swap();
    __imp__sub_00172A42(ctx, base);
    if (g_standing_in) g_standing_in->Swap();
}

// 0x166D27 (this = menu; canvas, x, y, width, height; ret 20) draws the slots
X86_EXTERN_FUNC(__imp__sub_00166D27);
X86_FUNC(sub_00166D27) {
    const uint32_t menu = ctx.ecx, canvas = R32(ctx.esp + 4);
    const int x = int(R32(ctx.esp + 8)), y = int(R32(ctx.esp + 12)), w = int(R32(ctx.esp + 16));
    if (g_standing_in) g_standing_in->Swap();
    __imp__sub_00166D27(ctx, base);
    if (g_latest.there) {
        // as the game places the others: two lines of its small font apart
        const int line = y + 5 + 2 * int(kLatest) * TextHeight(ctx, canvas);
        const bool chosen = R32(menu + kChosen) == kLatest && InList(menu);
        W32(canvas + kColor, R32(canvas + kDark));
        if (chosen) Highlight(ctx, menu, canvas, x + 10, line, 480);
        Draw(ctx, canvas, x + 20, line, GuestText(language::Text("LATEST: ") + g_latest.label));
    }
    if (g_standing_in) g_standing_in->Swap();
    cursor::AddList(menu, x, y + 5, w, 2 * TextHeight(ctx, canvas), 0, g_latest.there ? 4 : 3, kChosen, InList(menu));
}
