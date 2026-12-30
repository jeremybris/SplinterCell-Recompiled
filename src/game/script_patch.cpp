// Changes in the scripts' code, and calls out of it into C++: see Patch and Native in script.h.
//
// In memory the code is the file's, with names as 4 byte numbers and objects as addresses. The engine has 0x1000 places for its
// own functions; the last one, 6F FF in the code, is empty in this game and calls ours. Its one parameter is a constant
// with our number, 6F FF 1D <4 bytes> 16: the engine reads all code through when it looks for garbage, so ours has to be whole.
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <unordered_set>
#include <vector>

#include "core/log.h"
#include "cpu/x86_ops.h"
#include "kernel/kernel.h"
#include "menu.h"
#include "script.h"
#include "script_engine.h"

using namespace kernel;

namespace dispatch {
uint32_t HostThunk(X86Func* fn);  // sdk/runtime/cpu/dispatch.cpp
}

namespace script {

namespace {

constexpr uint32_t kOurs = 0xFFF;                  // 6F FF
constexpr int kAny = -1;
constexpr uint8_t kNothing = 0x0B, kEndOfCall = 0x16;

struct Named {
    std::string name;
    Handler run;
};
std::vector<Patch*>& Patches() {
    static std::vector<Patch*> v;
    return v;
}
std::vector<Named>& Natives() {
    static std::vector<Named> v;
    return v;
}

void Out(X86Context& __restrict ctx, uint8_t*) {  // this = object; stack frame, result; ret 8
    const uint32_t stack = R32(ctx.esp + 4), code = R32(stack + kAt), id = R32(code + 1);
    W32(stack + kAt, code + 6);
    Frame f;
    f.self = ctx.ecx;
    f.function = R32(stack + kNode);
    f.stack = stack;
    f.locals = R32(stack + kLocals);
    f.result = R32(ctx.esp + 8);
    if (id < Natives().size()) Natives()[id].run(f);
    W32(0x2DA818, 0);  // the variable last looked at: a result of ours is none
    W32(0x2DA820, 0);
    Return(ctx, 0, 2);
}

uint32_t ObjectAt(const std::string& path) {
    if (const Ref o = Find(path)) return o;
    // a sound, a texture: its whole path with the package
    const std::string wanted = Lower(path), last = path.substr(path.rfind('.') + 1);
    const uint32_t name = Name(last.c_str()).id, objects = R32(kObjects), count = R32(kObjectCount);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t o = R32(objects + 4 * i);
        if (!o || R32(o + kName) != name) continue;
        uint32_t top = o;
        while (R32(top + kOuter)) top = R32(top + kOuter);
        if (top != o && Lower(Name::Of(R32(top + kName)).Text() + "." + PathOf(o)) == wanted) return o;
    }
    return 0;
}

struct Places {
    int append = -1, next = -1;
};

// the words as bytes, kAny for ??. False, with the word, if one means nothing here
bool Compile(const char* text, const Places& places, std::vector<int>& out, std::string& bad) {
    std::istringstream in(text);
    std::string w;
    auto add = [&](uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i) out.push_back(int(v >> 8 * i & 0xFF));
    };
    while (in >> w) {
        bad = w;
        const size_t colon = w.find(':');
        const std::string kind = colon == std::string::npos ? "" : w.substr(0, colon), rest = colon == std::string::npos ? w : w.substr(colon + 1);
        if (w == "??") out.push_back(kAny);
        else if (w == "@append" || w == "@next") {
            const int at = w == "@next" ? places.next : places.append;
            if (at < 0) return false;
            add(uint32_t(at), 2);
        } else if (w[0] == '@') add(uint32_t(std::strtoul(w.c_str() + 1, nullptr, 16)), 2);
        else if (kind == "i") add(uint32_t(std::strtol(rest.c_str(), nullptr, 0)), 4);
        else if (kind == "f") {
            const float f = std::strtof(rest.c_str(), nullptr);
            uint32_t v;
            std::memcpy(&v, &f, 4);
            add(v, 4);
        } else if (kind == "n") add(Name(rest.c_str()).id, 4);
        else if (kind == "s") {
            for (const char c : rest) out.push_back(c == '~' ? ' ' : uint8_t(c));
            out.push_back(0);
        } else if (kind == "o") {
            const uint32_t o = ObjectAt(rest);
            if (!o) return false;
            add(o, 4);
        } else if (kind == "p") {
            const size_t dot = rest.rfind('.');
            const Ref owner = dot == std::string::npos ? 0 : Find(rest.substr(0, dot));
            const uint32_t p = owner ? PropertyIn(owner, rest.substr(dot + 1)) : 0;
            if (!p) return false;
            add(p, 4);
        } else if (kind == "cpp") {
            const auto& all = Natives();
            const auto it = std::find_if(all.begin(), all.end(), [&](const Named& n) { return n.name == rest; });
            if (it == all.end()) return false;
            out.push_back(0x6F);
            out.push_back(0xFF);
            out.push_back(0x1D);
            add(uint32_t(it - all.begin()), 4);
            out.push_back(kEndOfCall);
        } else {
            char* end = nullptr;
            const unsigned long v = std::strtoul(w.c_str(), &end, 16);
            if (*end || w.size() != 2) return false;
            out.push_back(int(v));
        }
    }
    return true;
}

bool Apply(const Patch& p, uint32_t node) {
    auto refuse = [&](const std::string& why) {
        LOGE("script: %s is left as it is: %s", p.path, Printable(why).c_str());
        return false;
    };
    std::vector<int> find, with, more;
    std::string bad;
    if (!Compile(p.find, {}, find, bad)) return refuse("nothing here is " + bad);
    const uint32_t code = R32(node + kCode), size = R32(node + kCode + 4);
    int at = -1, times = 0;
    for (uint32_t i = 0; !find.empty() && i + find.size() <= size; ++i) {
        const bool here = std::equal(find.begin(), find.end(), static_cast<const uint8_t*>(HostPtr(code + i)), [](int want, uint8_t is) { return want == kAny || want == is; });
        if (here) at = int(i), ++times;
    }
    if (times != 1) return refuse("the statement is there " + std::to_string(times) + " times");
    const Places places{int(size), at + int(find.size())};
    if (!Compile(p.replace, places, with, bad) || !Compile(p.append, places, more, bad)) return refuse("nothing here is " + bad);
    if (with.size() > find.size()) return refuse("the new statement is longer than the old one, " + std::to_string(with.size()) + " to " + std::to_string(find.size()));
    if (std::count(with.begin(), with.end(), kAny) || std::count(more.begin(), more.end(), kAny)) return refuse("?? is for find alone");
    with.resize(find.size(), kNothing);
    for (size_t i = 0; i < with.size(); ++i) G<uint8_t>(code + uint32_t(at) + uint32_t(i)) = uint8_t(with[i]);
    if (!more.empty()) {
        W32(node + kCode + 4, size + uint32_t(more.size()));
        W32(node + kCode + 8, size + uint32_t(more.size()));
        menu_ui::This(Context(), 0x3EB70, node + kCode, {1});  // more room, from the engine's own memory
        for (size_t i = 0; i < more.size(); ++i) G<uint8_t>(R32(node + kCode) + size + uint32_t(i)) = uint8_t(more[i]);
    }
    LOGI("script: %s changed at %X", p.path, at);
    return true;
}

// ---- Code as the words of a Patch: SC_SCRIPT_DUMP

struct Lister {
    uint32_t code, size, at = 0;
    std::string line;
    bool lost = false;

    void Word(const std::string& s) { line += (line.empty() ? "" : " ") + s; }
    uint8_t Byte() {
        if (at >= size) return lost = true, uint8_t(0);
        const uint8_t b = G<uint8_t>(code + at++);
        char t[4];
        std::snprintf(t, sizeof(t), "%02X", b);
        Word(t);
        return b;
    }
    uint32_t Four() {
        const uint32_t v = at + 4 <= size ? R32(code + at) : 0;
        at += 4;
        return v;
    }
    void Place() {
        char t[8];
        std::snprintf(t, sizeof(t), "@%X", R16(code + at));
        at += 2;
        Word(t);
    }
    uint32_t NameWord() {
        const uint32_t n = Four();
        Word("n:" + (n ? Name::Of(n).Text() : std::string("None")));
        return n;
    }
    void ObjectWord() {
        const uint32_t o = Four();
        if (!o) return Word("i:0");
        const Field f = FieldOf(o);
        if (f == Field::Property) return Word("p:" + PathOf(o));
        if (f != Field::None) return Word("o:" + PathOf(o));
        uint32_t top = o;
        while (R32(top + kOuter)) top = R32(top + kOuter);
        Word("o:" + Name::Of(R32(top + kName)).Text() + "." + PathOf(o));
    }
    void Until16() {
        while (!lost && Expression() != kEndOfCall) {}
    }
    void Some(int n) {
        while (n-- && !lost) Expression();
    }
    int Expression() {
        const int op = Byte();
        if (lost) return -1;
        if (op >= 0x70) return Until16(), op;
        if (op >= 0x60) return Byte(), Until16(), op;
        switch (op) {
            case 0x00: case 0x01: case 0x02: case 0x20: case 0x29: ObjectWord(); break;
            case 0x04: case 0x0D: case 0x0E: case 0x2D: case 0x37: Expression(); break;
            case 0x05: case 0x39: Byte(); Expression(); break;
            case 0x06: Place(); break;
            case 0x07: case 0x09: case 0x18: Place(); Expression(); break;
            case 0x08: case 0x0B: case 0x16: case 0x17: case 0x25: case 0x26: case 0x27: case 0x28: case 0x2A: case 0x30: case 0x31: break;
            case 0x0A:
                if (const bool last = R16(code + at) == 0xFFFF; Place(), !last) Expression();
                break;
            case 0x0C:
                while (!lost && NameWord()) Word("i:" + std::to_string(Four()));
                Word("i:" + std::to_string(Four()));
                break;
            case 0x0F: case 0x14: case 0x10: case 0x1A: Some(2); break;
            case 0x11: Some(4); break;
            case 0x12: case 0x19: Expression(); Place(); Byte(); Expression(); break;
            case 0x13: case 0x2E: case 0x36: ObjectWord(); Expression(); break;
            case 0x1B: case 0x38: NameWord(); Until16(); break;
            case 0x1C: ObjectWord(); Until16(); break;
            case 0x1D: Word("i:" + std::to_string(int32_t(Four()))); break;
            case 0x1E: {
                const uint32_t v = Four();
                float f;
                std::memcpy(&f, &v, 4);
                char t[32];
                std::snprintf(t, sizeof(t), "f:%.9g", double(f));
                Word(t);
                break;
            }
            case 0x1F: {
                std::string s;
                while (at < size && G<char>(code + at)) s += G<char>(code + at) == ' ' ? '~' : G<char>(code + at), ++at;
                ++at;
                Word("s:" + s);
                break;
            }
            case 0x21: NameWord(); break;
            case 0x22: case 0x23:
                for (int i = 0; i < 12; ++i) Byte();
                break;
            case 0x24: case 0x2C: Byte(); break;
            case 0x2F: Expression(); Place(); break;
            case 0x32: case 0x33: ObjectWord(); Some(2); break;
            case 0x34:
                while (at < size && (Byte() | Byte())) {}
                break;
            default: lost = true;
        }
        return op;
    }
};

void List(const std::string& path, uint32_t node) {
    Lister l{R32(node + kCode), R32(node + kCode + 4)};
    LOGR("script: code of %s, %u bytes", path.c_str(), l.size);
    while (l.at < l.size && !l.lost) {
        const uint32_t from = l.at;
        l.line.clear();
        l.Expression();
        LOGR("script:  %4X  %s%s", from, Printable(l.line).c_str(), l.lost ? "  (not understood)" : "");
    }
}

void ListWanted() {
    static std::vector<std::string> wanted = [] {
        std::vector<std::string> v;
        const char* s = std::getenv("SC_SCRIPT_DUMP");
        std::istringstream in(s ? s : "");
        for (std::string p; std::getline(in, p, ',');) v.push_back(p);
        return v;
    }();
    std::erase_if(wanted, [](const std::string& p) {
        const Ref node = Find(p);
        if (node) List(p, node);
        return node != 0;
    });
}

}  // namespace

Patch::Patch(const char* path_, const char* find_, const char* replace_, const char* append_) : path(path_), find(find_), replace(replace_), append(append_) {
    Patches().push_back(this);
}
Native::Native(const char* name, Handler run) { Natives().push_back({name, run}); }

void ApplyPatches() {
    static bool ready = false;
    if (const uint32_t place = kOpcodes + 4 * kOurs; !ready) {
        ready = true;
        if (R32(place) != kUnknownCode) LOGE("script: code 6F FF is taken: %08X", R32(place));
        W32(place, dispatch::HostThunk(Out));
    }
    ListWanted();
    for (Patch* p : Patches()) {
        if (p->state != Patch::Waiting) continue;
        if (const Ref node = Find(p->path)) {
            p->state = Apply(*p, node) ? Patch::Done : Patch::Refused;
            p->node = node;
        }
    }
}

void ForgetPatches(const std::unordered_set<uint32_t>& alive) {
    for (Patch* p : Patches())
        if (p->state != Patch::Waiting && !alive.contains(p->node)) p->state = Patch::Waiting;
}

}  // namespace script
