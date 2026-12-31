// The game writes its vertex programs itself and makes each when it first draws with it, which holds the picture up. Those the
// levels were seen to use are made here as soon as there is a device, so their shaders are built while the level loads.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <set>
#include <string>

#include "core/log.h"
#include "menu.h"
#include "script.h"

using namespace kernel;
using menu_ui::This;
using menu_ui::Virtual;

namespace {

// of the render device: where it keeps each program, by its offset
constexpr uint32_t kFirst = 0x5804, kEnd = 0x6674, kFixedA = 0x66D4, kFixedB = 0x66D8, kFixedC = 0x636C;
constexpr uint32_t kOwners[] = {0x5844, 0x5E48, 0x624C, 0x6260, 0x62E4, 0x6328, 0x6370};
constexpr uint32_t kHandle = 0x454;  // of the object around a program
constexpr uint32_t kNone = ~0u;

constexpr uint16_t kSlots[] = {
    #include "vertex_programs.inc"
    0};

uint32_t g_device = 0;

uint32_t Generate(X86Context& ctx, uint32_t slot) {
    auto in = [&](uint32_t from, uint32_t to) { return slot >= from && slot < to; };
    auto call = [&](uint32_t fn, uint32_t cache, std::initializer_list<uint32_t> a) { return This(ctx, fn, g_device + cache, a); };
    if (in(0x5804, 0x5844)) { const uint32_t i = (slot - 0x5804) / 4, j = i >> 1; return call(0x10D350, 0x5800, {j >> 2, 0, 0, 0, 0, j & 3, i & 1}); }
    if (in(0x5848, 0x5E48)) {
        const uint32_t i = (slot - 0x5848) / 4, r = i >> 4, q = r / 3;
        return call(0x109C30, 0x5844, {q >> 1, i & 3, q & 1, r % 3, i >> 3 & 1, i >> 2 & 1, 6});
    }
    if (in(0x5E4C, 0x624C)) { const uint32_t i = (slot - 0x5E4C) / 4; return call(0x1098B0, 0x5E48, {i >> 6, i & 63, 0, 0, 0, 0, 6}); }
    if (in(0x6250, 0x6260)) { const uint32_t i = (slot - 0x6250) / 4; return call(0x10B940, 0x624C, {i >> 1, i & 1}); }
    if (in(0x6264, 0x62E4)) { const uint32_t i = (slot - 0x6264) / 4; return call(0x10AAF0, 0x6260, {i >> 3, i >> 2 & 1, i & 3}); }
    if (in(0x62E8, 0x6328)) { const uint32_t i = (slot - 0x62E8) / 4; return call(0x10C4F0, 0x62E4, {i >> 2, i & 3}); }
    if (in(0x632C, 0x636C)) { const uint32_t i = (slot - 0x632C) / 4; return call(0x10C950, 0x6328, {i >> 2, i & 3}); }
    if (in(0x6374, 0x6674)) { const uint32_t i = (slot - 0x6374) / 4, r = i >> 4; return call(0x10CB70, 0x6370, {r / 3, i & 3, r % 3, i >> 3 & 1, i >> 2 & 1}); }
    return kNone;
}

// 0xF5D30 (text, 0, declaration, where the handle goes)
void Assemble(X86Context& ctx, uint32_t text, uint32_t declaration, uint32_t out) { CallGuest(ctx, 0xF5D30, {R32(text), 0, declaration, out}); }

uint32_t Wrap(X86Context& ctx, uint32_t handle) {
    const uint32_t memory = Virtual(ctx, R32(0x2B1518), 0, {0x460, 0x2605E0});  // the engine's allocator, as at 0xFC5B2
    return memory ? This(ctx, 0xFE4A0, memory, {g_device, handle}) : 0;
}

bool Make(X86Context& ctx, uint32_t slot) {
    const uint32_t at = g_device + slot;
    if (R32(at)) return false;
    if (slot == kFixedA) { Assemble(ctx, 0x2C794C, 0x2C7928, at); return true; }
    if (slot == kFixedB) {  // drawn through the object at 0x388EB8
        Assemble(ctx, 0x2C7950, 0x2C7938, at);
        W32(0x388EB8, Wrap(ctx, R32(at)));
        return true;
    }
    uint32_t handle;
    if (slot == kFixedC) {
        static const uint32_t out = mem::AllocSystem(4);
        Assemble(ctx, 0x2C7E0C, 0x2C7DF8, out);
        handle = R32(out);
    } else {
        handle = Generate(ctx, slot);
    }
    if (!handle || handle == kNone) return false;
    const uint32_t object = Wrap(ctx, handle);
    if (object) W32(at, object);
    return object != 0;
}

// with XBE_SHADER_LIST=<file> the slots in use are written to <file>.programs
script::Tick g_record{[](const script::Moment&) {
    static const char* const file = std::getenv("XBE_SHADER_LIST");
    if (!file || !g_device) return;
    static std::set<uint32_t> seen;
    auto look = [&](uint32_t slot) {
        const uint32_t v = R32(g_device + slot);
        if (!v || seen.count(slot)) return;
        if (slot < kEnd && R32(v + kHandle) == kNone) return;  // a kind the game has no program for
        seen.insert(slot);
        if (FILE* f = std::fopen((std::string(file) + ".programs").c_str(), "ab")) {
            std::fprintf(f, "0x%X\n", slot);
            std::fclose(f);
        }
    };
    for (uint32_t slot = kFirst; slot < kEnd; slot += 4) {
        bool owner = false;
        for (const uint32_t o : kOwners) owner |= slot == o;
        if (!owner) look(slot);
    }
    look(kFixedA);
    look(kFixedB);
}};

}  // namespace

// SetRes 0xF6FC0 (this = the render device; ret 16): makes the Direct3D device
X86_EXTERN_FUNC(__imp__sub_000F6FC0);
X86_FUNC(sub_000F6FC0) {
    const uint32_t device = ctx.ecx;
    __imp__sub_000F6FC0(ctx, base);
    if (R32(device + 0x5844) != device) return;  // no device, or none that runs programs
    g_device = device;
    int made = 0;
    for (const uint16_t slot : kSlots)
        if (slot) made += Make(ctx, slot);
    if (made) LOGI("vertex programs: %d made ahead", made);
}
