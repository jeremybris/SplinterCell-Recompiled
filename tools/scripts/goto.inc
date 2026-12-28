
// Test helper, not in the game: append to src/game/hooks.cpp and build. SC_GOTO="<seconds>:<class>:<index>:<ahead>:<side>:<turn>,..." puts Sam beside an actor
#include <ctime>
X86_EXTERN_FUNC(__imp__sub_0008E700);
X86_EXTERN_FUNC(__imp__sub_000890D0);
X86_FUNC(sub_0008E700) {
    const uint32_t level = ctx.ecx;
    auto r32 = [&](uint32_t p) { uint32_t v; std::memcpy(&v, base + p, 4); return v; };
    auto rf = [&](uint32_t p) { float v; std::memcpy(&v, base + p, 4); return v; };
    auto w32 = [&](uint32_t p, uint32_t v) { std::memcpy(base + p, &v, 4); };
    auto wf = [&](uint32_t p, float v) { std::memcpy(base + p, &v, 4); };
    auto cls = [&](uint32_t a) { return Narrow(base, r32(r32(0x33834C) + 4 * r32(r32(a + 0x24) + 0x20)) + 0xC); };
    static size_t done = 0;
    static std::string plan = std::getenv("SC_GOTO") ? std::getenv("SC_GOTO") : "";
    float t, ahead, side; int idx, turn; char want[64];
    if (done < plan.size() && std::sscanf(plan.c_str() + done, "%f:%63[^:]:%d:%f:%f:%d", &t, want, &idx, &ahead, &side, &turn) == 6 &&
        std::clock() / float(CLOCKS_PER_SEC) > t) {
        const size_t c = plan.find(',', done);
        done = c == std::string::npos ? plan.size() : c + 1;
        const uint32_t list = r32(level + 0x2C), n = r32(level + 0x30);
        uint32_t sam = 0, pc = 0, target = 0; int seen = 0;
        for (uint32_t i = 0; i < n; ++i) {
            const uint32_t a = r32(list + 4 * i);
            if (!a) continue;
            const std::string name = cls(a);
            if (name == "ESam") sam = a;
            if (name == "EPlayerController") pc = a;
            if (name == want) {
                LOGR("GOTO %s %d at %.0f %.0f %.0f yaw %d", want, seen, rf(a + 0xC4), rf(a + 0xC8), rf(a + 0xCC), r32(a + 0xD4) & 0xFFFF);
                if (seen++ == idx) target = a;
            }
            if (name.find("Player") != std::string::npos || name.find("Sam") != std::string::npos) LOGR("GOTO who %s", name.c_str());
        }
        if (sam && target) {
            const float yaw = float(r32(target + 0xD4) & 0xFFFF) * 6.2831853f / 65536;
            const float x = rf(target + 0xC4) + std::cos(yaw) * ahead - std::sin(yaw) * side;
            const float y = rf(target + 0xC8) + std::sin(yaw) * ahead + std::cos(yaw) * side;
            const float z = rf(target + 0xCC);
            for (float up : {0.f, 20.f, -20.f, 40.f}) {
                const X86Context saved = ctx;
                ctx.esp -= 32;
                w32(ctx.esp, 0); w32(ctx.esp + 4, sam); wf(ctx.esp + 8, x); wf(ctx.esp + 12, y); wf(ctx.esp + 16, z + up);
                w32(ctx.esp + 20, 0); w32(ctx.esp + 24, 0); w32(ctx.esp + 28, 0);
                ctx.ecx = level;
                __imp__sub_000890D0(ctx, base);
                const uint32_t ok = ctx.eax;
                ctx = saved;
                LOGR("GOTO moved to %.0f %.0f %.0f: %u", x, y, z + up, ok);
                if (ok) break;
            }
            const uint32_t face = (r32(target + 0xD4) + turn) & 0xFFFF;
            w32(sam + 0xD4, face); if (pc) { w32(pc + 0xD4, face); w32(pc + 0xD0, 0); }
        }
    }
    __imp__sub_0008E700(ctx, base);
}
