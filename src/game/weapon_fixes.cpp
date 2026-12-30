// Fixes to the weapons, from Enhanced SC (MIT, (c) 2026 Joshhhuaaa)
#include "script.h"

namespace {

// EBeretta92FS.uc: it sat too far forward in the hand
script::OnLoad g_beretta{"EBeretta92FS", [](script::Ref cls) { script::SetDefault(cls, "PrePivot", script::Vector{-3, 0, 0}); }};

}  // namespace
