// For testing, by the environment alone: SC_SCRIPT_DO="8:state Player.myHUD s_Cinematic;9:get Sam.Health;..." does things in the
// scripts so many seconds after the level began (its loads too: the clock is the program's, from the first Tick on).
//   get <variable>                     set <variable> <value>           into the log
//   state <object> [state [label]]     goes there, or tells where it is
//   call <object> <function> [value ...]
//   spawn <class> [units ahead]        before Sam; it is then Last
//   go <class> [number] [ahead] [side] puts Sam beside an actor of the level, looking at it
//   list <class>                       the actors of a class
//   console <line>                     a command of the engine's, as TRAVEL MAPNAME=1_2_1DefenseMinistry
//   save                               as at a checkpoint of the training: the latest checkpoint
// @1_1_0 before it: only in maps that begin so; @2: only in the second level that this run of the game begins.
// An object is Player, Sam, Level, Last, a class, its first actor (EPawn#2: the third), or the name of an actor, and may go on: Player.ActiveGun. Values: 5, 0.5, true, n:Name,
// v:1,2,3 for a vector, r:0,16384,0 for a rotator, o:Player.EPawn for an object, - for one left out, else text.
//
// SC_SCRIPT_TEST=1 tries the parts of script.h against the game 2 seconds into a level, and says OK or FAILED for each.
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <sstream>

#include "common/controls.h"
#include "core/log.h"
#include "kernel/kernel.h"
#include "script.h"
#include "unreal.h"

using namespace script;

namespace {

struct Step {
    float at;
    std::string what;
};
Ref g_last = 0;

// the object a path begins with, and the rest
Ref Root(std::string& path) {
    const size_t dot = path.find('.');
    const std::string first = path.substr(0, dot);
    path = dot == std::string::npos ? "" : path.substr(dot + 1);
    if (unreal::Same(first, "Player")) return Player();
    if (unreal::Same(first, "Sam")) return PlayerPawn();
    if (unreal::Same(first, "Level")) return Level();
    if (unreal::Same(first, "Last")) return g_last;
    const size_t sign = first.find('#'), n = sign == std::string::npos ? 0 : size_t(std::atoi(first.c_str() + sign + 1));  // EPawn#2: the third
    const std::vector<Ref> all = Actors(first.substr(0, sign).c_str());
    if (n < all.size()) return all[n];
    for (const Ref a : Actors("Actor"))
        if (unreal::Same(unreal::NameOf(a), first.c_str())) return a;
    return 0;
}

Ref Object(std::string path) {
    const Ref root = Root(path);
    return path.empty() ? root : Get<Ref>(root, path);
}

Value Parse(const std::string& s) {
    float a = 0, b = 0, c = 0;
    if (s == "-") return kSkip;
    if (s == "true" || s == "false") return s == "true";
    if (s.starts_with("n:")) return Name(s.c_str() + 2);
    if (s.starts_with("o:")) return Object(s.substr(2));
    if (s.starts_with("c:")) return Find(s.substr(2));
    if (std::sscanf(s.c_str(), "v:%f,%f,%f", &a, &b, &c) == 3) return Vector{a, b, c};
    if (std::sscanf(s.c_str(), "r:%f,%f,%f", &a, &b, &c) == 3) return Rotator{int(a), int(b), int(c)};
    char* end = nullptr;
    const float f = std::strtof(s.c_str(), &end);
    if (*end) return s;
    return s.find('.') == std::string::npos ? Value(int(f)) : Value(f);
}

std::string Show(const Slot& s) {
    std::string t;
    Vector v;
    Ref o = 0;
    float f = 0;
    char buffer[96];
    if (!s) return "not there";
    if (s.kind == Kind::Object && Read(s, o)) return o ? unreal::NameOf(o) + " (" + PathOf(ClassOf(o)) + ")" : "None";
    if (Read(s, t)) return "\"" + t + "\"";
    if (Read(s, v)) {
        Rotator r;
        Read(s, r);
        std::snprintf(buffer, sizeof(buffer), "%g %g %g, as a rotator %d %d %d", double(v.x), double(v.y), double(v.z), r.pitch, r.yaw, r.roll);
        return buffer;
    }
    if (!Read(s, f)) return "of another kind";
    std::snprintf(buffer, sizeof(buffer), "%g", double(f));
    return buffer;
}

void Do(const std::string& what) {
    std::istringstream in(what);
    std::string verb, a, b, c;
    in >> verb;
    if (verb.starts_with('@')) {
        const bool number = verb.find_first_not_of("0123456789", 1) == std::string::npos;
        if (number ? controls::LevelsBegun() != std::atoi(verb.c_str() + 1) : MapName().compare(0, verb.size() - 1, verb, 1) != 0) return;
        in >> verb;
    }
    if (verb == "console") {
        std::getline(in >> std::ws, a);
        Call(Player(), "ConsoleCommand", {a});
        return LOGR("script test: console %s", a.c_str());
    }
    in >> a >> b >> c;
    const std::string whole = a;
    std::string answer = "?";
    if (verb == "get" || verb == "set") {
        const Ref root = Root(a);
        const std::string before = Show(Look(root, a));
        if (verb == "set") Set(root, a, Parse(b));
        answer = verb == "set" ? before + " -> " + Show(Look(root, a)) : before;
    } else if (verb == "state") {
        const Ref o = Object(a);
        if (!b.empty()) GotoState(o, b.c_str(), c.empty() ? nullptr : c.c_str());
        answer = unreal::StateOf(o);
    } else if (verb == "call") {
        const Ref o = Object(a);
        std::vector<Value> v;
        if (!c.empty()) v.push_back(Parse(c));
        for (std::string more; in >> more;) v.push_back(Parse(more));
        v.resize(6);  // the rest left out
        const Result r = Call(o, b.c_str(), {v[0], v[1], v[2], v[3], v[4], v[5]});
        char buffer[64];
        std::snprintf(buffer, sizeof(buffer), "%s, result %d or %g", r.ran ? "ran" : "did not run", r.Get<int>(), double(r.Get<float>()));
        answer = buffer;
    } else if (verb == "spawn") {
        const Ref sam = PlayerPawn();
        const float ahead = b.empty() ? 80.0f : std::strtof(b.c_str(), nullptr), yaw = float(Get<Rotator>(sam, "Rotation").yaw) * 6.2831853f / 65536;
        Vector at = Get<Vector>(sam, "Location");
        at.x += std::cos(yaw) * ahead, at.y += std::sin(yaw) * ahead;
        g_last = Spawn(a.c_str(), sam, sam, at);
        answer = g_last ? unreal::NameOf(g_last) : "nothing";
    } else if (verb == "list") {
        answer.clear();
        for (const Ref o : Actors(a.c_str())) answer += unreal::NameOf(o) + " [" + unreal::StateOf(o) + "] at " + Show(Look(o, "Location")).substr(0, Show(Look(o, "Location")).find(',')) + "; ";
    } else if (verb == "go") {
        std::string d;
        in >> d;
        const std::vector<Ref> all = Actors(a.c_str());
        const size_t n = b.empty() ? 0 : size_t(std::atoi(b.c_str()));
        const Ref sam = PlayerPawn();
        if (n < all.size()) {
            const float ahead = c.empty() ? 60.0f : std::strtof(c.c_str(), nullptr), side = d.empty() ? 0 : std::strtof(d.c_str(), nullptr);
            const Rotator turn = Get<Rotator>(all[n], "Rotation");
            const float yaw = float(turn.yaw) * 6.2831853f / 65536;
            const Vector there = Get<Vector>(all[n], "Location");
            bool moved = false;
            for (const float up : {0.0f, 20.0f, 40.0f, -20.0f}) {
                const Vector to{there.x + std::cos(yaw) * ahead - std::sin(yaw) * side, there.y + std::sin(yaw) * ahead + std::cos(yaw) * side, there.z + up};
                if (!moved) moved = Call(sam, "SetLocation", {to}).Get<bool>();
            }
            const Rotator face{0, turn.yaw + 32768, 0};
            Set(sam, "Rotation", face);
            Set(Player(), "Rotation", face);
            answer = unreal::NameOf(all[n]) + (moved ? "" : ", no room there");
        }
    } else if (verb == "save") {
        // the engine's command line (this = engine + 0x2C; command, output; ret 8), as in checkpoint.cpp
        answer = Call(Player(), "ConsoleCommand", {"SAVEGAME FILENAME=TEMP"}).ran ? "asked" : "not asked";
    }
    LOGR("script test: %s %s: %s", verb.c_str(), whole.c_str(), Printable(answer).c_str());
}

std::vector<Step> Plan() {
    std::vector<Step> v;
    const char* s = std::getenv("SC_SCRIPT_DO");
    std::istringstream in(s ? s : "");
    for (std::string part; std::getline(in, part, ';');) {
        const size_t colon = part.find(':');
        if (colon != std::string::npos) v.push_back({std::strtof(part.c_str(), nullptr), part.substr(colon + 1)});
    }
    return v;
}

Tick g_tick{[](const Moment& m) {
    static std::vector<Step> plan = Plan();
    static size_t next = 0;
    static float now = 0;
    static int level = 0;
    static const bool by_level = std::any_of(plan.begin(), plan.end(), [](const Step& s) { return s.what[0] == '@' && std::isdigit(uint8_t(s.what[1])); });
    if (by_level && std::exchange(level, controls::LevelsBegun()) != controls::LevelsBegun()) next = 0, now = 0;
    if (next >= plan.size()) return;
    now += m.real;
    while (next < plan.size() && now >= plan[next].at) Do(plan[next++].what);
}};

// ---- SC_SCRIPT_TEST

const bool g_testing = std::getenv("SC_SCRIPT_TEST") != nullptr;
struct Kept {
    int number;
    float level;
};
Store<Kept> g_kept{"test", kSaved};
struct Seen {
    int walking = 0, base = 0, together = 0;  // calls of the state's PlayerTick, of the one above, of that from within ours
    float outer = 0;
    bool inside = false, same_time = true;
} g_seen;

void Check(const char* what, bool ok) {
    if (ok) LOGI("script test: OK      %s", what);
    else LOGE("script test: FAILED  %s", what);
}

void RegisterTestHooks() {
    // an event the engine sends, in a state's version of it, which calls Super
    Hook("EPlayerController.s_PlayerWalking.PlayerTick", [](Frame& f) {
        ++g_seen.walking;
        g_seen.outer = f.Get<float>("DeltaTime");
        g_seen.inside = true;
        f.Original();
        g_seen.inside = false;
    });
    Hook("PlayerController.PlayerTick", [](Frame& f) {
        ++g_seen.base;
        g_seen.together += g_seen.inside;
        g_seen.same_time &= f.Get<float>("DeltaTime") == g_seen.outer;
        f.Original();
    });
    // a result: two hooks on one function, the first around the second around the game's
    Hook("EPlayerController.GetSniperPosVar", [](Frame& f) {
        f.Original();
        float r = 0;
        Read(f.Returned(), r);
        f.Return(r * 10);
    });
    Hook("EPlayerController.GetSniperPosVar", [](Frame& f) {
        f.Original();
        float r = 0;
        Read(f.Returned(), r);
        f.Return(r + 2);
    });
    // one Sam inherits, skipped
    Hook("EPawn.GetMoveSpeed", [](Frame& f) { f.Return(123.0f); });
    // a parameter changed before the game's code sees it
    Hook("Actor.GetItemName", [](Frame& f) {
        if (f.Get<std::string>("FullName") == "A.B.Change") f.Set("FullName", "A.B.Changed");
        f.Original();
    });
}
// "return 1.0" becomes "return a constant from C++, or 4 if that is false": through code behind the end
Patch *g_moved, *g_refused;
void RegisterTestPatches() {
    static Native no{"TestNo", [](Frame& f) { f.Return(false); }};
    static Patch moved{"EPlayerController.GetSniperPosVar", "04 1E f:1", "06 @append", "07 @19 cpp:TestNo 04 1E f:9 04 1E f:4"};
    static Patch refused{"EPawn.GetMoveSpeed", "04 1E f:77", "04 1E f:78"};
    g_moved = &moved, g_refused = &refused;
}
const bool g_registered = g_testing && (RegisterTestHooks(), RegisterTestPatches(), true);

template <class F>
void Cost(const char* what, F run) {
    constexpr int kTimes = 20000;
    const auto began = std::chrono::steady_clock::now();
    for (int i = 0; i < kTimes; ++i) run();
    LOGI("script test: %.0f ns for %s", std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - began).count() / kTimes, what);
}

void TryAll() {
    const Ref player = Player(), sam = PlayerPawn();
    Check("a state's event and the Super call in it, once each", g_seen.walking > 10 && g_seen.together == g_seen.walking && g_seen.base == g_seen.walking);
    Check("their parameter", g_seen.same_time && g_seen.outer > 0);
    Check("a patch, and one whose bytes are not there", g_moved->state == Patch::Done && g_refused->state == Patch::Refused);
    Check("two hooks around a result, from patched code", Call(player, "GetSniperPosVar").Get<float>() == 60.0f);
    Check("an inherited function skipped", Call(sam, "GetMoveSpeed").Get<float>() == 123.0f);
    Check("text in and out", Call(player, "GetItemName", {"A.B.Cdef"}).Get<std::string>() == "Cdef");
    Check("a parameter changed", Call(player, "GetItemName", {"A.B.Change"}).Get<std::string>() == "Changed");
    Check("one of the engine's functions, a vector", std::abs(Call(player, "VSize", {Vector{3, 4, 12}}).Get<float>() - 13) < 0.1f);
    Check("a name", Call(player, "GetStateName").Get<Name>().Text() == unreal::StateOf(player));

    const bool bit = Get<bool>(player, "bNoLedgePush"), other = Get<bool>(player, "bInTransition");
    Set(player, "bNoLedgePush", !bit);
    Check("a bit, and the one beside it", Get<bool>(player, "bNoLedgePush") == !bit && Get<bool>(player, "bInTransition") == other);
    Set(player, "bNoLedgePush", bit);
    const Vector at = Get<Vector>(sam, "Location");
    Check("a member of a struct", Get<float>(player, "EPawn.Location.Z") == at.z && at.z != 0);
    Check("a byte", Get<int>(sam, "Physics") == 1);
    const int attached = Count(sam, "Attached");
    Check("an array", attached > 0 && Get<Ref>(Get<Ref>(sam, "Attached[0]"), "Base") == sam && !Get<Ref>(sam, "Attached[999]"));
    const Name tag = Get<Name>(sam, "Tag");
    Set(sam, "Tag", Name("FrameworkTest"));
    Check("a name of our own", Get<Name>(sam, "Tag").Text() == "FrameworkTest");
    Set(sam, "Tag", tag);
    Check("classes", Call(sam, "IsA", {Name("EPawn")}).Get<bool>() && !Call(sam, "IsA", {Name("Weapon")}).Get<bool>());
    Check("what is not there", !Look(sam, "NoSuchVariable") && !Call(sam, "NoSuchFunction").ran && !Find("NoSuchClass"));

    constexpr const char* kMade = "ETimer";  // no body, so there is always room
    const size_t before = Actors(kMade).size();
    const Ref made = Spawn(kMade, sam, 0, {at.x, at.y, at.z + 60});
    Check("an actor made", made && Actors(kMade).size() == before + 1);
    if (made) {
        Call(made, "Destroy");
        Check("and gone", Actors(kMade).size() == before);
    }
    const Slot health = Look(sam, "Health");
    int read = 0;
    Cost("a variable by its name", [&] { read += Get<int>(sam, "Health"); });
    Cost("one kept as a Slot", [&] { Read(health, read); });
    Cost("a call", [&] { Call(player, "ReduceCameraSpeed"); });
    Cost("a call with two hooks on it", [&] { Call(player, "GetSniperPosVar"); });
    Cost("all actors of a class", [&] { read += int(Actors("EPawn").size()); });
    g_kept[0].number = 7;
    g_kept[sam] = {42, 1.5f};
    Check("our own values", g_kept.Find(sam) && g_kept[sam].number == 42 && !g_kept.Find(player));
}

OnLevel g_level{[](bool from_save) {
    if (!g_testing) return;
    LOGI("script test: %s begins%s", MapName().c_str(), from_save ? ", from a save" : "");
    if (!from_save) return;
    const Kept* of_sam = g_kept.Find(PlayerPawn());
    Check("our own values, from the save", of_sam && of_sam->number == 42 && of_sam->level == 1.5f && g_kept[0].number == 7);
}};
Tick g_try{[](const Moment& m) {
    static float played = 0;
    if (!g_testing || played > 2) return;
    played += m.seconds;
    if (played > 2) TryAll();
}};

}  // namespace
