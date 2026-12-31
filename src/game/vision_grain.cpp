// The grain of night and thermal vision at the pace it had on the console. It is one picture of noise, turned and moved by three
// random numbers that are new for every picture: at 60 it swarmed twice as fast as at the console's 30. Here the three stay for
// a thirtieth of a second. Its size stays the game's: the port draws at the console's proportions already.
//
// After Enhanced SC (MIT, (c) 2026 Joshhhuaaa; src/fixes/vision_grain.cpp).
#include <chrono>

#include "kernel/kernel.h"

using namespace kernel;

namespace {

struct Grain {
    uint32_t from[3];  // where its three calls come back to: the angle, down, across
    double value[3] = {};
    int64_t step = -1;
    bool fresh = false;
};
Grain g_grains[] = {{{0x106F93, 0x106F9C, 0x106FA9}},   // night vision
                    {{0x1079B8, 0x1079C1, 0x1079CE}}};  // thermal vision

int64_t Step() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count() * 30 / 1000;
}

}  // namespace

// appFrand 0x292C0: a random number from 0 to 1 in st0
X86_EXTERN_FUNC(__imp__sub_000292C0);
X86_FUNC(sub_000292C0) {
    const uint32_t from = R32(ctx.esp);
    __imp__sub_000292C0(ctx, base);
    if (from < 0x106F93 || from > 0x1079CE) return;
    for (Grain& g : g_grains)
        for (int i = 0; i < 3; ++i) {
            if (from != g.from[i]) continue;
            if (i == 0) {
                const int64_t now = Step();
                g.fresh = now != g.step;
                g.step = now;
            }
            if (g.fresh) g.value[i] = X87_ST(0);
            else X87_ST(0) = g.value[i];
            return;
        }
}
