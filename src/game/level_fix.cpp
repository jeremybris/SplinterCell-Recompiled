#include "level_fix.h"

#include <vector>

#include "core/log.h"
#include "kernel/kernel.h"
#include "script_engine.h"
#include "unreal.h"

using namespace kernel;
using namespace script;

namespace level_fix {

namespace {

struct JumpRule {
    const char *pattern, *label;
    bool (*run)(Ref);
};
std::vector<JumpRule>& Jumps() {
    static std::vector<JumpRule> v;
    return v;
}
std::vector<Wait*>& Waits() {
    static std::vector<Wait*> v;
    return v;
}
Store<int> g_waiting{"waiting_label", kSaved};  // of a pattern: which of Waits() came, + 1

bool Is(Ref pattern, const char* class_name) { return unreal::Same(PathOf(ClassOf(pattern)), class_name); }

Hook g_jump{"EPattern.EventJump", [](Frame& f) {
                const Name label = f.Get<Name>("JumpLabel");
                const std::string cls = PathOf(ClassOf(f.self)), text = label.Text();
                for (const JumpRule& r : Jumps()) {
                    if (!unreal::Same(cls, r.pattern) || (r.label && !unreal::Same(text, r.label))) continue;
                    if (r.run(f.self)) return LOGI("level: %s stays away from %s", cls.c_str(), text.c_str());
                }
                for (size_t i = 0; i < Waits().size(); ++i) {
                    const Wait& w = *Waits()[i];
                    if (!unreal::Same(cls, w.pattern) || !unreal::Same(text, w.label)) continue;
                    const int at = CodeAt(f.self);
                    if (at < 0 || at >= w.until) continue;
                    LOGI("level: %s waits with %s", w.pattern, w.label);
                    g_waiting[f.self] = int(i) + 1;
                    return;
                }
                f.Original();
            }};

Hook g_end{"EPattern.End", [](Frame& f) {
               f.Original();
               int* const waiting = g_waiting.Find(f.self);
               if (!waiting || !*waiting) return;
               const size_t i = size_t(*waiting) - 1;
               *waiting = 0;
               if (i < Waits().size() && Is(f.self, Waits()[i]->pattern)) Jump(f.self, Waits()[i]->label);
           }};

}  // namespace

OnJump::OnJump(const char* pattern, const char* label, bool (*run)(Ref)) { Jumps().push_back({pattern, label, run}); }
Wait::Wait(const char* p, const char* l, int u) : pattern(p), label(l), until(u) { Waits().push_back(this); }

Ref Named(const char* class_name, const char* name) {
    for (const Ref a : Actors(class_name))
        if (unreal::Same(unreal::NameOf(a), name)) return a;
    return 0;
}

Ref PawnOf(Ref pattern, int i) {
    if (i >= Count(pattern, "Characters") && Count(pattern, "Characters") > 0) return 0;
    return Get<Ref>(Get<Ref>(pattern, "Characters[" + std::to_string(i) + "]"), "Pawn");
}

bool Dead(Ref pawn) { return !pawn || Get<int>(pawn, "Health") <= 0; }

bool Down(Ref pawn) {
    return Dead(pawn) || unreal::Same(unreal::StateOf(pawn), "s_Unconscious") ||
           unreal::Same(unreal::StateOf(Get<Ref>(pawn, "Controller")), "s_Unconscious");
}

int CodeAt(Ref pattern) {
    if (!unreal::Same(unreal::StateOf(pattern), "Pattern")) return -1;
    const uint32_t frame = R32(pattern + kStateFrame), node = frame ? R32(frame + kStateNode) : 0;
    const uint32_t at = frame ? R32(frame + kAt) : 0;
    return node && at ? int(at - R32(node + kCode)) : -1;
}

bool OnMap(const char* name) { return unreal::Same(MapName(), name); }

Ref Goal(const char* id) {
    const Name name(id);
    int n = 0;
    for (Ref node = Get<Ref>(Player(), "GoalList.FirstNode"); node && n < 100; node = Get<Ref>(node, "NextNode"), ++n) {
        const Ref note = Get<Ref>(node, "Data");
        if (note && Get<Name>(note, "ID") == name) return note;
    }
    return 0;
}

bool GoalDone(const char* id) {
    const Ref note = Goal(id);
    return note && Get<bool>(note, "bCompleted");
}

void Jump(Ref pattern, const char* label) { Call(pattern, "EventJump", {Name(label)}); }

}  // namespace level_fix
