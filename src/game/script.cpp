// Script objects, calls and hooks: see script.h.
//
// UObject::ProcessInternal 0x33180 (this = object; stack frame, result; ret 8) runs every script function that is not the
// engine's own, whoever calls it: CallFunction 0x34D20 from other scripts, ProcessEvent 0x34F20 from the engine. The frame
// names the function that was chosen, by state and class, so a hook finds it by its address alone. States run through the
// interpreter's functions at kOpcodes directly.
#include "script.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <unordered_map>
#include <unordered_set>

#include "core/log.h"
#include "cpu/x86_ops.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
#include "menu.h"
#include "script_engine.h"
#include "unreal.h"

using namespace kernel;
using menu_ui::This;
using menu_ui::Virtual;

X86_EXTERN_FUNC(__imp__sub_00033180);

namespace script {

namespace {

X86Context* g_ctx = nullptr;
uint32_t g_engine = 0;

struct Hooked {
    std::string path;
    Handler run;
};
struct Loading_ {
    std::string path;
    void (*run)(Ref);
    Ref done = 0;  // the class it ran for
};
// filled by static objects in any order, so made on first use
std::vector<Hooked>& Hooks() {
    static std::vector<Hooked> v;
    return v;
}
std::vector<Loading_>& Loads() {
    static std::vector<Loading_> v;
    return v;
}
std::vector<void (*)(const Moment&)>& Ticks() {
    static std::vector<void (*)(const Moment&)> v;
    return v;
}
std::vector<void (*)(bool)>& Levels() {
    static std::vector<void (*)(bool)> v;
    return v;
}

std::unordered_map<std::string, uint32_t> g_index;  // classes, states, functions, structs by path in lower case
std::unordered_set<uint32_t> g_indexed;

struct Key {
    uint32_t owner;
    std::string name;
    bool operator==(const Key&) const = default;
};
struct Hasher {
    size_t operator()(const Key& k) const { return std::hash<std::string>{}(k.name) ^ (k.owner * 0x9E3779B1u); }
};
std::unordered_map<Key, uint32_t, Hasher> g_found;  // variables by where they were asked for
std::unordered_map<uint32_t, Field> g_fields;       // by class
std::unordered_map<uint32_t, Kind> g_kinds;

std::string NameText(uint32_t id) {
    std::string s;
    if (id >= R32(kNameCount)) return s;
    const uint32_t entry = R32(R32(kNameTable) + 4 * id);
    for (uint32_t at = entry + 0xC; entry && s.size() < 63; at += 2) {
        const uint16_t c = R16(at);
        if (!c) break;
        s += char(c);
    }
    return s;
}

uint32_t GuestWords(const std::string& s) {  // UTF-16, good until the next call
    constexpr uint32_t kMax = 1024;
    static const uint32_t at = mem::AllocSystem(kMax * 2);
    const uint32_t n = std::min<uint32_t>(uint32_t(s.size()), kMax - 1);
    for (uint32_t i = 0; i <= n; ++i) W16(at + 2 * i, i < n ? uint8_t(s[i]) : 0);
    return at;
}

std::string PackageOf(uint32_t object) {
    uint32_t top = object;
    for (int i = 0; i < 16 && R32(top + kOuter); ++i) top = R32(top + kOuter);
    return top == object ? std::string() : NameText(R32(top + kName));
}

void Missing(uint32_t owner, std::string_view name) {
    static std::unordered_set<std::string> said;
    const std::string what = PathOf(owner) + " has no " + std::string(name);
    if (said.insert(what).second) LOGE("script: %s", Printable(what).c_str());
}

// ---- Which functions have hooks

using Chain = std::vector<Handler>;

struct Known {
    uint32_t function = 0;
    const Chain* chain = nullptr;  // null for none, as nearly all
};
constexpr uint32_t kKnown = 1 << 15;  // the game has some 7000 functions at most in a map
Known g_known[kKnown];
uint32_t g_known_count = 0;

uint32_t Hash(uint32_t function) { return (function >> 4) * 0x9E3779B1u >> 17; }

const Chain* Learn(uint32_t function, uint32_t slot) {
    static std::map<std::string, std::unique_ptr<Chain>> chains;
    const std::string path = Lower(PathOf(function)), whole = Lower(PackageOf(function)) + "." + path;
    std::unique_ptr<Chain>& chain = chains[path];
    if (!chain) {
        chain = std::make_unique<Chain>();
        for (const Hooked& h : Hooks())
            if (h.path == path || h.path == whole) chain->push_back(h.run);
    }
    const Chain* found = chain->empty() ? nullptr : chain.get();
    if (found) LOGI("script: hook on %s", path.c_str());
    if (g_known_count < kKnown / 2) {
        g_known[slot] = {function, found};
        ++g_known_count;
    }
    return found;
}

inline const Chain* ChainOf(uint32_t function) {
    uint32_t i = Hash(function);
    while (g_known[i].function) {
        if (g_known[i].function == function) return g_known[i].chain;
        i = (i + 1) & (kKnown - 1);
    }
    return Learn(function, i);
}

// ProcessInternal does nothing for an event its state has turned off (Disable, ignores), or for a singular function that is
// running already
bool Skipped(uint32_t self, uint32_t function) {
    constexpr uint32_t kFirstProbe = 300, kLastProbe = 364, kSingular = 0x20;
    const uint32_t name = R32(function + kName), frame = R32(self + kStateFrame);
    if (name >= kFirstProbe && name < kLastProbe && frame && !(R64(frame + kProbes) >> (name - kFirstProbe) & 1)) return true;
    return R32(function + kFunctionFlags) & kSingular & R32(self + kObjectFlags);
}

// ---- What has been loaded

void Scan() {
    const uint32_t objects = R32(kObjects), count = R32(kObjectCount);
    const auto began = std::chrono::steady_clock::now();
    size_t fresh = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t o = R32(objects + 4 * i);
        if (!o) continue;
        const Field f = FieldOf(o);
        if (f == Field::None || f == Field::Property || !g_indexed.insert(o).second) continue;
        ++fresh;
        const std::string path = Lower(PathOf(o));
        g_index.emplace(path, o);
        g_index.emplace(Lower(PackageOf(o)) + "." + path, o);
    }
    if (!fresh) return;
    ApplyPatches();
    for (Loading_& l : Loads()) {
        if (l.done) continue;
        const auto it = g_index.find(l.path);
        if (it == g_index.end()) continue;
        l.done = it->second;
        l.run(it->second);
    }
    LOGI("script: %d classes, states and functions more, %d objects, %.1f ms", int(fresh), int(count),
         std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
}

// The engine throws away what nothing uses, a few times while a level loads. Others may then be at the same addresses
void Forget() {
    std::unordered_set<uint32_t> alive;
    for (uint32_t i = 0, count = R32(kObjectCount); i < count; ++i)
        if (const uint32_t o = R32(R32(kObjects) + 4 * i)) alive.insert(o);
    const size_t gone = std::erase_if(g_indexed, [&](uint32_t o) { return !alive.contains(o); });
    if (!gone) return;
    std::erase_if(g_index, [&](const auto& i) { return !alive.contains(i.second); });
    std::fill(std::begin(g_known), std::end(g_known), Known{});
    g_known_count = 0;
    g_found.clear(), g_fields.clear(), g_kinds.clear();
    for (Loading_& l : Loads())
        if (!alive.contains(l.done)) l.done = 0;
    ForgetPatches(alive);
    LOGI("script: %d classes, states and functions are gone", int(gone));
}

// ---- Measuring: SC_SCRIPT_STATS=1

const bool g_stats = std::getenv("SC_SCRIPT_STATS") != nullptr;
uint64_t g_calls = 0, g_hooked = 0;

void Stats() {
    static int frames = 0;
    static uint64_t calls = 0, hooked = 0;
    if (++frames < 300) return;
    // the look-up alone, over functions as they come
    std::vector<uint32_t> all;
    for (const Known& k : g_known)
        if (k.function) all.push_back(k.function);
    uint64_t sum = 0;
    const auto began = std::chrono::steady_clock::now();
    for (int n = 0; n < 200; ++n)
        for (const uint32_t f : all) sum += uint64_t(ChainOf(f) != nullptr);
    const double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - began).count();
    LOGR("script: %.0f calls a frame, %.1f of them hooked, look-up %.1f ns (%d functions known, %d)", double(g_calls - calls) / frames,
         double(g_hooked - hooked) / frames, ns / 200 / double(std::max<size_t>(all.size(), 1)), int(all.size()), int(sum / 200));
    frames = 0, calls = g_calls, hooked = g_hooked;
}

}  // namespace

// ---- Runs one hooked call

struct Runner {
    static void Run(X86Context& ctx, uint32_t self, uint32_t stack, uint32_t result, const Chain& chain) {
        Frame f;
        f.self = self;
        f.function = R32(stack + kNode);
        f.stack = stack;
        f.locals = R32(stack + kLocals);
        f.result = result;
        f.chain_ = &chain;
        f.code_ = R32(stack + kAt);
        f.Original();
        ctx.ecx = self;
    }
};

void Frame::Original() {
    if (!chain_) return;  // a Native has none
    if (next_ < chain_->size()) {
        const Handler run = (*chain_)[next_++];
        run(*this);
        --next_;
        return;
    }
    X86Context& ctx = *g_ctx;
    W32(stack + kAt, code_);  // from its beginning, should it run twice
    const uint32_t esp = ctx.esp;
    ctx.esp -= 12;
    W32(ctx.esp, 0xFFFFFFF0u);
    W32(ctx.esp + 4, stack);
    W32(ctx.esp + 8, result);
    ctx.ecx = self;
    __imp__sub_00033180(ctx, g_base);
    ctx.esp = esp;
}

// ---- Names

Name::Name(const char* text) {
    if (!text || !*text || unreal::Same(text, "None")) return;
    static std::unordered_map<std::string, uint32_t> made;
    auto [it, fresh] = made.try_emplace(text, 0);
    if (fresh) {
        static const uint32_t cell = mem::AllocSystem(4);
        constexpr uint32_t kAdd = 1;
        This(*g_ctx, 0x411A0, cell, {GuestWords(text), kAdd});  // FName(text, whether to make it)
        it->second = R32(cell);
        constexpr uint32_t kStays = 0x4000000;  // or the next garbage collection gives its number to another
        W32(R32(R32(kNameTable) + 4 * it->second) + 4, R32(R32(R32(kNameTable) + 4 * it->second) + 4) | kStays);
    }
    id = it->second;
}
Name Name::Of(uint32_t id) {
    Name n;
    n.id = id;
    return n;
}
std::string Name::Text() const { return NameText(id); }

std::string Printable(std::string s) {
    for (char& c : s)
        if (uint8_t(c) < 32 || uint8_t(c) > 126) c = '?';
    return s;
}

X86Context& Context() { return *g_ctx; }

// ---- Finding

std::string Lower(std::string_view s) {
    std::string r(s);
    for (char& c : r) c = c >= 'A' && c <= 'Z' ? char(c + 32) : c;
    return r;
}

Field FieldOf(uint32_t object) {
    const uint32_t cls = R32(object + kClass);
    if (!cls) return Field::None;
    const auto [it, fresh] = g_fields.try_emplace(cls, Field::None);
    if (!fresh) return it->second;
    const std::string n = Lower(NameText(R32(cls + kName)));
    return it->second = n == "function" ? Field::Function : n == "state" ? Field::State : n == "class" ? Field::Class : n == "struct" ? Field::Struct
                      : n == "enum" ? Field::Enum : n.size() > 8 && n.ends_with("property") ? Field::Property : Field::None;
}

Kind KindOf(uint32_t property) {
    const auto [it, fresh] = g_kinds.try_emplace(R32(property + kClass), Kind::Other);
    if (!fresh) return it->second;
    static const std::pair<const char*, Kind> kNames[] = {
        {"byteproperty", Kind::Byte}, {"intproperty", Kind::Int}, {"boolproperty", Kind::Bool}, {"floatproperty", Kind::Float},
        {"objectproperty", Kind::Object}, {"classproperty", Kind::Object}, {"nameproperty", Kind::Name}, {"strproperty", Kind::String},
        {"structproperty", Kind::Struct}, {"arrayproperty", Kind::Array}};
    const std::string n = Lower(NameText(R32(R32(property + kClass) + kName)));
    for (const auto& [name, kind] : kNames)
        if (n == name) it->second = kind;
    return it->second;
}

std::string PathOf(Ref object) {
    std::string s;
    for (int i = 0; i < 16 && object && R32(object + kOuter); ++i, object = R32(object + kOuter)) {
        const std::string n = NameText(R32(object + kName));
        s = s.empty() ? n : n + "." + s;
    }
    return s;
}

Ref Find(const std::string& path) {
    const auto it = g_index.find(Lower(path));
    return it == g_index.end() ? 0 : it->second;
}

static bool Below(uint32_t cls, uint32_t parent) {
    for (int i = 0; cls && i < 64; ++i, cls = R32(cls + kSuper))
        if (cls == parent) return true;
    return false;
}

Ref FindObject(const char* class_name, const char* name) {
    const uint32_t cls = Find(class_name), objects = R32(kObjects), count = R32(kObjectCount);
    if (!cls) return 0;
    const uint32_t id = Name(name).id;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t o = R32(objects + 4 * i);
        if (o && R32(o + kName) == id && Below(R32(o + kClass), cls)) return o;
    }
    return 0;
}

Ref ClassOf(Ref object) { return object ? R32(object + kClass) : 0; }
Ref OuterOf(Ref object) { return object ? R32(object + kOuter) : 0; }

static uint32_t InTable(uint32_t owner, uint32_t name) {  // of a class or state: also what it takes over from its parents
    for (uint32_t f = R32(owner + 0x70 + 4 * (name & 0xFF)); f; f = R32(f + 0x34))
        if (R32(f + kName) == name) return f;
    return 0;
}

Ref FunctionOf(Ref object, const char* function) {
    if (!object) return 0;
    const uint32_t name = Name(function).id, frame = R32(object + kStateFrame), state = frame ? R32(frame + kStateNode) : 0;
    uint32_t f = state ? InTable(state, name) : 0;
    if (!f) f = InTable(R32(object + kClass), name);
    return f && FieldOf(f) == Field::Function ? f : 0;
}

static uint32_t LevelObject() { return g_engine ? R32(g_engine + 0x13C) : 0; }

Ref Level() {
    const uint32_t level = LevelObject();
    return level && R32(level + 0x30) ? R32(R32(level + 0x2C)) : 0;
}
Ref Player() {
    const uint32_t client = g_engine ? R32(g_engine + 0x48) : 0;
    return client && R32(client + 0x34) ? R32(R32(R32(client + 0x30)) + 0x34) : 0;
}
Ref PlayerPawn() { return Player() ? Get<Ref>(Player(), "Pawn") : 0; }

std::vector<Ref> Actors(const char* class_name) {
    std::vector<Ref> found;
    const uint32_t cls = Find(class_name), level = LevelObject();
    if (!cls || !level) return found;
    const uint32_t actors = R32(level + 0x2C), count = R32(level + 0x30);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t a = R32(actors + 4 * i);
        if (a && Below(R32(a + kClass), cls) && !Get<bool>(a, "bDeleteMe")) found.push_back(a);
    }
    return found;
}

std::string MapName() {
    const uint32_t level = Level(), about = level ? R32(level + 0x60) : 0;
    if (!about || !R32(about + 0x60)) return {};
    std::string s;
    for (uint32_t at = R32(about + 0x5C); s.size() < 260 && R16(at); at += 2) s += char(R16(at));
    if (const size_t slash = s.find_last_of("\\/"); slash != std::string::npos) s.erase(0, slash + 1);
    return s.substr(0, s.find('.'));
}

// ---- Variables

uint32_t PropertyIn(uint32_t owner, std::string_view name) {
    const auto [it, fresh] = g_found.try_emplace(Key{owner, std::string(name)}, 0);
    if (!fresh) return it->second;
    const std::string wanted = Lower(name);
    int depth = 0;
    for (uint32_t s = owner; s && depth < 32; s = R32(s + kSuper), ++depth) {
        for (uint32_t p = R32(s + kChildren), n = 0; p && n < 4096; p = R32(p + kNext), ++n)
            if (FieldOf(p) == Field::Property && Lower(NameText(R32(p + kName))) == wanted) return it->second = p;
        if (FieldOf(s) == Field::Function) break;  // the function it replaces has variables of its own
    }
    Missing(owner, name);
    return 0;
}

Slot LookIn(uint32_t owner, uint32_t base, std::string_view path) {
    Slot s;
    while (owner && base) {
        const size_t dot = path.find('.');
        std::string_view name = path.substr(0, dot);
        int index = -1;
        if (const size_t bracket = name.find('['); bracket != std::string_view::npos) {
            index = std::atoi(std::string(name.substr(bracket + 1)).c_str());
            name = name.substr(0, bracket);
        }
        uint32_t p = PropertyIn(owner, name);
        if (!p) return {};
        uint32_t at = base + R16(p + kOffset);
        if (KindOf(p) == Kind::Array && index >= 0) {
            if (index >= int(R32(at + 4))) return {};
            p = R32(p + kInner);
            at = R32(at) + uint32_t(index) * R16(p + kElement);
        } else if (index > 0) {
            if (index >= int(R16(p + kCount))) return {};
            at += uint32_t(index) * R16(p + kElement);
        }
        s.at = at;
        s.property = p;
        s.kind = KindOf(p);
        s.mask = s.kind == Kind::Bool ? R32(p + kInner) : 0;
        if (dot == std::string_view::npos) return s;
        path.remove_prefix(dot + 1);
        if (s.kind == Kind::Struct) {
            owner = R32(p + kInner);
            base = at;
        } else if (s.kind == Kind::Object) {
            base = R32(at);
            owner = base ? R32(base + kClass) : 0;
        } else {
            Missing(p, path);
            return {};
        }
    }
    return {};
}

Slot Look(Ref object, std::string_view path) { return object ? LookIn(R32(object + kClass), object, path) : Slot{}; }
Slot LookDefault(Ref cls, std::string_view path) { return cls ? LookIn(cls, R32(cls + kDefaults), path) : Slot{}; }

bool Has(Ref object, const char* property) {
    const std::string wanted = Lower(property);
    int depth = 0;
    for (uint32_t s = ClassOf(object); s && depth < 32; s = R32(s + kSuper), ++depth)
        for (uint32_t p = R32(s + kChildren), n = 0; p && n < 4096; p = R32(p + kNext), ++n)
            if (FieldOf(p) == Field::Property && Lower(NameText(R32(p + kName))) == wanted) return true;
    return false;
}

int Count(Ref object, std::string_view array) {
    const Slot s = Look(object, array);
    return s.kind == Kind::Array ? int(R32(s.at + 4)) : 0;
}

bool Read(const Slot& s, float& v) {
    switch (s.kind) {
        case Kind::Byte: return v = G<uint8_t>(s.at), true;
        case Kind::Int: return v = float(int32_t(R32(s.at))), true;
        case Kind::Bool: return v = R32(s.at) & s.mask ? 1.0f : 0.0f, true;
        case Kind::Float: return v = G<float>(s.at), true;
        default: return false;
    }
}
bool Read(const Slot& s, int& v) {
    float f = 0;
    if (s.kind == Kind::Int || s.kind == Kind::Object || s.kind == Kind::Name) return v = int(R32(s.at)), true;
    if (!Read(s, f)) return false;
    v = int(std::clamp(f, -2147483520.0f, 2147483520.0f));
    return true;
}
bool Read(const Slot& s, uint8_t& v) {
    int i = 0;
    if (!Read(s, i)) return false;
    v = uint8_t(i);
    return true;
}
bool Read(const Slot& s, bool& v) {
    if (s.kind == Kind::Object || s.kind == Kind::Name) return v = R32(s.at) != 0, true;
    float f = 0;
    if (!Read(s, f)) return false;
    v = f != 0;
    return true;
}
bool Read(const Slot& s, Ref& v) {
    if (s.kind != Kind::Object && s.kind != Kind::Int) return false;
    v = R32(s.at);
    return true;
}
bool Read(const Slot& s, Name& v) {
    if (s.kind != Kind::Name) return false;
    v.id = R32(s.at);
    return true;
}
bool Read(const Slot& s, Vector& v) {
    if (s.kind != Kind::Struct || R16(s.property + kElement) != sizeof(v)) return false;
    std::memcpy(&v, HostPtr(s.at), sizeof(v));
    return true;
}
bool Read(const Slot& s, Rotator& v) {
    if (s.kind != Kind::Struct || R16(s.property + kElement) != sizeof(v)) return false;
    std::memcpy(&v, HostPtr(s.at), sizeof(v));
    return true;
}
bool Read(const Slot& s, std::string& v) {
    if (s.kind == Kind::Name) return v = NameText(R32(s.at)), true;
    if (s.kind != Kind::String) return false;
    v.clear();
    const uint32_t text = R32(s.at), n = R32(s.at + 4);
    for (uint32_t i = 0; i + 1 < n && text; ++i) {
        const uint16_t c = R16(text + 2 * i);
        v += c < 256 ? char(c) : '?';
    }
    return true;
}

// a string of the engine's: its text, its length with the closing zero, and what it has room for
void Assign(uint32_t string, const std::string& text) {
    W32(string + 4, 0);
    W32(string + 8, 0);
    This(*g_ctx, 0x3EB70, string, {2});  // gives back what it has
    if (!text.empty()) This(*g_ctx, 0x16410, string, {GuestWords(text)});
}

bool Write(const Slot& s, const Value& v) {
    using T = Value::Type;
    if (!s || v.type == T::Skip) return false;
    const bool number = v.type == T::Bool || v.type == T::Int || v.type == T::Float;
    const int whole = v.type == T::Float ? int(v.f[0]) : v.i;
    switch (s.kind) {
        case Kind::Byte:
            if (number) return G<uint8_t>(s.at) = uint8_t(whole), true;
            break;
        case Kind::Int:
            if (number) return W32(s.at, uint32_t(whole)), true;
            break;
        case Kind::Float:
            if (number) return G<float>(s.at) = v.type == T::Float ? v.f[0] : float(v.i), true;
            break;
        case Kind::Bool:
            if (number || v.type == T::Object) {
                const bool on = v.type == T::Float ? v.f[0] != 0 : v.u != 0;
                return W32(s.at, on ? R32(s.at) | s.mask : R32(s.at) & ~s.mask), true;
            }
            break;
        case Kind::Object:
            if (v.type == T::Object || (v.type == T::Int && !v.i)) return W32(s.at, v.u), true;
            break;
        case Kind::Name:
            if (v.type == T::Name) return W32(s.at, v.u), true;
            if (v.type == T::String) return W32(s.at, Name(v.s.c_str()).id), true;
            break;
        case Kind::String:
            if (v.type == T::String) return Assign(s.at, v.s), true;
            break;
        case Kind::Struct:
            if ((v.type == T::Vector || v.type == T::Rotator) && R16(s.property + kElement) == 12) return std::memcpy(HostPtr(s.at), v.f, 12), true;
            break;
        default: break;
    }
    static std::unordered_set<uint32_t> said;
    if (said.insert(s.property).second) LOGE("script: %s cannot hold what is written to it", Printable(NameText(R32(s.property + kName))).c_str());
    return false;
}

Value ValueOf(const Slot& s) {
    Value v;
    switch (s.kind) {
        case Kind::Byte: return Value(int(G<uint8_t>(s.at)));
        case Kind::Int: return Value(int(R32(s.at)));
        case Kind::Bool: return Value((R32(s.at) & s.mask) != 0);
        case Kind::Float: return Value(G<float>(s.at));
        case Kind::Object: return Value(Ref(R32(s.at)));
        case Kind::Name: return Value(Name::Of(R32(s.at)));
        case Kind::String: Read(s, v.s); v.type = Value::Type::String; return v;
        case Kind::Struct:
            if (Vector p; Read(s, p)) return Value(p);
            break;
        default: break;
    }
    return v;
}

bool SetDefault(Ref cls, std::string_view path, const Value& v) {
    const Slot s = LookDefault(cls, path);
    if (!s || s.kind == Kind::String || s.kind == Kind::Array) return false;
    const uint32_t base = R32(cls + kDefaults), offset = s.at - base, size = s.kind == Kind::Bool ? 4 : R16(s.property + kElement);
    if (offset + size > R32(cls + kSize)) return false;  // of another object
    std::string old(static_cast<const char*>(HostPtr(s.at)), size);
    auto same = [&](uint32_t at) {
        return s.kind == Kind::Bool ? !((R32(at) ^ G<uint32_t>(s.at)) & s.mask) : !std::memcmp(HostPtr(at), old.data(), size);
    };
    std::vector<uint32_t> places;
    const uint32_t objects = R32(kObjects), count = R32(kObjectCount);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t o = R32(objects + 4 * i);
        if (!o || o == cls) continue;
        if (FieldOf(o) == Field::Class) {
            if (Below(o, cls) && R32(o + kDefaults) && same(R32(o + kDefaults) + offset)) places.push_back(R32(o + kDefaults) + offset);
        } else if (Below(R32(o + kClass), cls) && same(o + offset)) {
            places.push_back(o + offset);
        }
    }
    if (!Write(s, v)) return false;
    for (const uint32_t at : places) {
        Slot there = s;
        there.at = at;
        Write(there, v);
    }
    return true;
}

// ---- Calls

const Value* Result::Find(const char* parameter) const {
    const auto it = values_.find(Lower(parameter));
    return it == values_.end() ? nullptr : &it->second;
}

Result CallFunction(Ref object, Ref function, std::initializer_list<Value> args) {
    constexpr uint32_t kFrame = 0x18, kFrameTable = 0x266DF8, kNativeFlag = 0x400, kScratch = 16;
    Result r;
    if (!object || !function || !R32(0x2DCA68)) return r;  // the last: scripts run
    X86Context& ctx = *g_ctx;
    const uint32_t esp = ctx.esp;
    const bool native = R32(function + kFunctionFlags) & kNativeFlag;
    const uint32_t size = (R32(function + kSize) + 15) & ~15u;
    ctx.esp = (ctx.esp - size) & ~15u;
    const uint32_t locals = ctx.esp;
    std::memset(HostPtr(locals), 0, size);

    std::string code;  // of a call: the parameters, each from our own locals
    uint32_t ret = 0;
    auto arg = args.begin();
    for (uint32_t p = R32(function + kChildren); p; p = R32(p + kNext)) {
        if (FieldOf(p) != Field::Property || !(R32(p + kFlags) & kParameter)) continue;
        if (R32(p + kFlags) & kReturn) {
            ret = p;
            continue;
        }
        const Kind kind = KindOf(p);
        const Slot s{locals + R16(p + kOffset), p, kind == Kind::Bool ? R32(p + kInner) : 0, kind};
        const bool given = arg != args.end() && arg->type != Value::Type::Skip;
        if (given && !Write(s, *arg)) LOGE("script: a parameter of %s is of another type", PathOf(function).c_str());
        if (arg != args.end()) ++arg;
        if (!given && !(R32(p + kFlags) & kOut)) {  // the engine's functions write what comes out where the parameter is
            code += '\x0B';
            continue;
        }
        if (kind == Kind::Bool) code += '\x2D';
        code += '\0';
        code.append(reinterpret_cast<const char*>(&p), 4);
    }
    code += "\x16\x0B\x0B\x0B";
    ctx.esp -= (uint32_t(code.size()) + 15) & ~15u;
    const uint32_t at = ctx.esp;
    std::memcpy(HostPtr(at), code.data(), code.size());
    ctx.esp -= kFrame + kScratch;
    const uint32_t frame = ctx.esp, scratch = frame + kFrame;
    std::memset(HostPtr(frame), 0, kFrame + kScratch);
    W32(frame, kFrameTable);
    W32(frame + kNode, function);
    W32(frame + kSelf, object);
    W32(frame + kAt, native ? at : R32(function + kCode));
    W32(frame + kLocals, locals);
    This(ctx, R32(function + kFunctionBody), object, {frame, ret ? locals + R16(ret + kOffset) : scratch});

    for (uint32_t p = R32(function + kChildren); p; p = R32(p + kNext)) {
        if (FieldOf(p) != Field::Property || !(R32(p + kFlags) & (kReturn | kOut))) continue;
        const Kind kind = KindOf(p);
        Slot s{locals + R16(p + kOffset), p, kind == Kind::Bool ? R32(p + kInner) : 0, kind};
        if (kind == Kind::Bool && p == ret) s.mask = ~0u;
        r.values_[p == ret ? "returnvalue" : Lower(NameText(R32(p + kName)))] = ValueOf(s);
    }
    for (uint32_t p = R32(function + kConstructed); p; p = R32(p + kNextConstructed)) Virtual(ctx, p, 0x98, {locals + R16(p + kOffset)});
    ctx.esp = esp;
    r.ran = true;
    return r;
}

Result Call(Ref object, const char* function, std::initializer_list<Value> args) {
    if (!object) return {};
    const uint32_t f = FunctionOf(object, function);
    if (!f) Missing(R32(object + kClass), function);
    return CallFunction(object, f, args);
}

void GotoState(Ref object, const char* state, const char* label) {
    if (label) Call(object, "GotoState", {Name(state), Name(label)});
    else Call(object, "GotoState", {Name(state)});
}

Ref Spawn(const char* class_name, Ref by, Ref owner, Vector location, Rotator rotation) {
    const Ref cls = Find(class_name);
    if (!cls) return LOGE("script: no class %s here", class_name), 0;
    return Call(by ? by : Level(), "Spawn", {cls, owner, kSkip, location, rotation}).Get<Ref>();
}

// ---- Frames

Slot Frame::Local(std::string_view path) const { return LookIn(function, locals, path); }

Slot Frame::Returned() const {
    Slot s;
    if (FieldOf(function) != Field::Function || !result || !chain_) return s;
    for (uint32_t p = R32(function + kChildren); p; p = R32(p + kNext)) {
        if (FieldOf(p) != Field::Property || !(R32(p + kFlags) & kReturn)) continue;
        s = {result, p, 0, KindOf(p)};
        if (s.kind == Kind::Bool) s.mask = 1;
    }
    return s;
}

void Frame::Return(const Value& v) {
    if (!result) return;
    if (chain_) {
        const Slot s = Returned();
        if (!s) return LOGE("script: %s has no result", PathOf(function).c_str());
        if (s.kind == Kind::Bool) W32(result, 0);
        Write(s, v);
    } else if (v.type == Value::Type::String) {
        Assign(result, v.s);
    } else if (v.type == Value::Type::Vector || v.type == Value::Type::Rotator) {
        std::memcpy(HostPtr(result), v.f, 12);
    } else if (v.type != Value::Type::Skip) {
        W32(result, v.u);
    }
}

bool Frame::In(const char* state) const { return unreal::Same(unreal::StateOf(self), state); }

// ---- Registering

Hook::Hook(const char* path, Handler run) { Hooks().push_back({Lower(path), run}); }
Tick::Tick(void (*run)(const Moment&)) { Ticks().push_back(run); }
OnLoad::OnLoad(const char* class_name, void (*run)(Ref)) { Loads().push_back({Lower(class_name), run}); }
OnLevel::OnLevel(void (*run)(bool)) { Levels().push_back(run); }

// ---- The engine's side

void ClearStores();  // script_store.cpp

namespace {
bool g_fresh = false, g_from_save = false;  // a level has begun, and how
}

namespace engine {

void Running(X86Context& ctx, uint32_t engine, float seconds) {
    g_ctx = &ctx;
    g_engine = engine;
    const uint32_t level = Level();
    if (!level || !Player() || Lower(MapName()) == "menu") return;
    if (g_fresh) {
        g_fresh = false;
        for (const auto run : Levels()) run(g_from_save);
    }
    Moment m;
    m.real = seconds;
    m.paused = Get<Ref>(level, "Pauser") != 0;
    m.seconds = m.paused ? 0 : seconds;
    for (const auto run : Ticks()) run(m);
    if (g_stats) Stats();
}

void Loaded() { g_fresh = g_from_save = true; }

}  // namespace engine

}  // namespace script

using namespace script;

X86_FUNC(sub_00033180) {
    const uint32_t stack = R32(ctx.esp + 4), function = R32(stack + kNode);
    g_ctx = &ctx;
    ++g_calls;
    const Chain* chain = ChainOf(function);
    if (!chain || Skipped(ctx.ecx, function)) [[likely]] return __imp__sub_00033180(ctx, base);
    ++g_hooked;
    Runner::Run(ctx, ctx.ecx, stack, R32(ctx.esp + 8), *chain);
    Return(ctx, 0, 2);
}

// UObject::EndLoad 0x48D80 (no arguments): all that is loaded comes to its end here, once the outermost one is done with what the
// files hold. Nothing of it has run yet
X86_EXTERN_FUNC(__imp__sub_00048D80);
X86_FUNC(sub_00048D80) {
    constexpr uint32_t kLoading = 0x33C378, kToLoad = 0x33C414;
    const bool some = R32(kLoading) == 1 && R32(kToLoad);
    __imp__sub_00048D80(ctx, base);
    if (!some || R32(kLoading)) return;
    g_ctx = &ctx;
    Scan();
}

// UObject::CollectGarbage 0x49C40 (flags to keep, ?)
X86_EXTERN_FUNC(__imp__sub_00049C40);
X86_FUNC(sub_00049C40) {
    __imp__sub_00049C40(ctx, base);
    Forget();
}

// UGameEngine::LoadMap 0x81860: a level from its beginning
X86_EXTERN_FUNC(__imp__sub_00081860);
X86_FUNC(sub_00081860) {
    g_ctx = &ctx;
    g_engine = ctx.ecx;
    ClearStores();
    g_fresh = true;
    g_from_save = false;
    __imp__sub_00081860(ctx, base);
}
