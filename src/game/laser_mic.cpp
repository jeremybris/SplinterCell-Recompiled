// The compass of the laser microphone in the Defense Ministry, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa; ELaserMicView.uc,
// DrawNoiseBars): those maps are turned by a quarter, so that the East Wing of the briefing lay in the north.
#include "script.h"

using script::Get;
using script::Ref;

namespace {

script::Hook g_compass{"ELaserMicView.DrawNoiseBars", [](script::Frame& f) {
    const Ref who = script::MapName().starts_with("1_2_") ? Get<Ref>(f.self, "Mic.Controller") : 0;
    const script::Rotator view = Get<script::Rotator>(who, "Rotation");
    if (who) script::Set(who, "Rotation.Yaw", view.yaw + 16384);
    f.Original();
    if (who) script::Set(who, "Rotation.Yaw", view.yaw);
}};

}  // namespace
