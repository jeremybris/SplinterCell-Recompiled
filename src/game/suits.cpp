// The suit Sam wears in each mission, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa): ESam.uc and ESamNPC.uc. The three suits are
// the ones on the disc: its missions use the first, the third in the first visit to the Chinese embassy, the second in the
// palace. The game loads the one of the level by its table (0x21CAF); any other is loaded here by the same function.
#include <iterator>
#include <string>

#include "common/enhanced.h"
#include "core/log.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
#include "mission_stats.h"
#include "script.h"

using namespace kernel;
using script::Get;
using script::Ref;

namespace {

#define SUIT(key, name) {"GAMEPLAY", "suit_" key, "SUIT: " name, {"AS THE LEVEL", "STANDARD", "BALACLAVA", "SHORT SLEEVES"}, 0}
enhanced::Option g_suits[stats::kMissions] = {
    SUIT("training", "TRAINING"),
    SUIT("police_station", "POLICE STATION"),
    SUIT("defense_ministry", "DEFENSE MINISTRY"),
    SUIT("oil_refinery", "OIL REFINERY"),
    SUIT("cia", "CIA HQ"),
    SUIT("kalinatek", "KALINATEK"),
    SUIT("chinese_embassy", "CHINESE EMBASSY"),
    SUIT("abattoir", "ABATTOIR"),
    SUIT("chinese_embassy_2", "CHINESE EMBASSY 2"),
    SUIT("presidential_palace", "PRESIDENTIAL PALACE"),
};
#undef SUIT

constexpr uint32_t kNames[] = {0x2617E8, 0x26131C, 0x2614C0};  // SamAMesh, SamBMesh, SamCMesh
constexpr uint32_t kTable = 0x2D66C4, kLevel = 0x2D5E44, kLine = 0x1C, kMesh = 8, kMeshClass = 0x38667C;

int g_worn = 0;  // what was put on last in this level: 0 for nothing yet

uint32_t NameOf(int suit) {
    if (suit) return kNames[suit - 1];
    const uint32_t table = R32(kTable);
    return table ? R32(table + kLine * R32(kLevel) + kMesh) : 0;
}

Ref Load(int suit) {
    const uint32_t name = NameOf(suit);
    if (!name || !R32(kMeshClass)) return 0;
    X86Context& ctx = script::Context();
    const X86Context saved = ctx;
    const Ref mesh = CallGuest(ctx, 0x4E740, {R32(kMeshClass), 0, name, 0, 2, 0});
    ctx = saved;
    return mesh;
}

int Wanted() {
    const int mission = stats::Mission(script::MapName());
    return mission < 0 ? 0 : g_suits[mission].Value();
}

void Dress(int suit) {
    const Ref mesh = Load(suit);
    if (!mesh) {
        LOGE("suits: %d is not there", suit);
        return;
    }
    for (const char* who : {"ESam", "ESamNPC"})
        for (const Ref sam : script::Actors(who))
            if (Get<Ref>(sam, "Mesh") != mesh) script::Set(sam, "Mesh", mesh);
    LOGR("suits: %d", suit);
}

script::OnLevel g_level{[](bool from_save) { g_worn = from_save ? -1 : 0; }};
script::Tick g_tick{[](const script::Moment&) {
    const int wanted = Wanted();
    if (wanted == g_worn) return;
    g_worn = wanted;
    Dress(wanted);
}};

}  // namespace
