// The game's own scripts from C++. The game runs most of its rules as UnrealScript, whose compiled code comes with every map, so
// none of it is in the recompiled program. Here C++ can stand before, after or in place of a script function, take the place of
// single statements, read and write what objects hold, and call what they can do, all by the names the scripts use.
//
//   static script::Hook fire{"EPlayerController.s_Carry.Fire", [](script::Frame& f) {
//       if (script::Get<int>(f.self, "EPawn.Health") > 0) f.Original();
//   }};
//
// It costs 2 ns for each of the 100 to 320 script calls of a frame, below a microsecond in all. A variable by its name takes
// 60 ns, one kept as a Slot 1 ns, a call 250 ns, Actors 13 us: once a frame is fine, once for every guard is not.
//
// Everything here belongs to the game's thread: inside a Hook, a Native, a Tick, an OnLoad or an OnLevel. Not on the panel's.
// Names are as in the scripts, upper and lower case alike. Something that is not there reads as 0 and is named once in the log.
#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

struct X86Context;

namespace script {

using Ref = uint32_t;  // an object of the game: its address, 0 for None

struct Name {  // of the engine's names; Name("None") is 0
    uint32_t id = 0;
    Name() = default;
    Name(const char* text);
    static Name Of(uint32_t id);
    std::string Text() const;
    bool operator==(const Name&) const = default;
};
struct Vector {
    float x = 0, y = 0, z = 0;
};
struct Rotator {
    int32_t pitch = 0, yaw = 0, roll = 0;
};

// ---- Finding

// "EPawn", "EPlayerController.s_Carry", "EPlayerController.s_Carry.Fire", with or without the package before it.
// A class that this map does not have is 0
Ref Find(const std::string& path);
Ref FindObject(const char* class_name, const char* name);  // any other object of that class or one below it: slow
std::string PathOf(Ref object);                             // of a class, state or function, without the package
Ref ClassOf(Ref object);
Ref OuterOf(Ref object);
Ref FunctionOf(Ref object, const char* function);           // the one that would run, in the state it is in
bool Has(Ref object, const char* property);

Ref Level();       // the LevelInfo, the first actor of the level
Ref Player();      // the EPlayerController, 0 before there is one
Ref PlayerPawn();  // Sam
std::vector<Ref> Actors(const char* class_name);  // of that class or one below it; those on their way out are left out
std::string MapName();                             // 1_1_0Tbilisi

// ---- What objects hold
//
// path goes on through objects, structs and arrays: "Health", "EPawn.Location.Z", "TransitionQueue[0].ATransition".
// T is bool, int, uint8_t, float, Ref, Name, Vector, Rotator or std::string. Numbers and bool are changed into one another

enum class Kind : uint8_t { None, Byte, Int, Bool, Float, Object, Name, String, Struct, Array, Other };
struct Slot {  // where a variable is
    uint32_t at = 0, property = 0, mask = 0;
    Kind kind = Kind::None;
    explicit operator bool() const { return at != 0; }
};
Slot Look(Ref object, std::string_view path);
Slot LookDefault(Ref cls, std::string_view path);  // the value a new object of the class starts with

bool Read(const Slot& s, bool& v);
bool Read(const Slot& s, int& v);
bool Read(const Slot& s, uint8_t& v);
bool Read(const Slot& s, float& v);
bool Read(const Slot& s, Ref& v);
bool Read(const Slot& s, Name& v);
bool Read(const Slot& s, Vector& v);
bool Read(const Slot& s, Rotator& v);
bool Read(const Slot& s, std::string& v);

// a value for a variable, a parameter or a result
struct Value {
    enum class Type : uint8_t { Skip, Bool, Int, Float, Object, Name, Vector, Rotator, String } type = Type::Skip;
    union {
        int32_t i;
        uint32_t u;
        float f[3];
        int32_t r[3];
    };
    std::string s;
    Value() : f{} {}  // an optional parameter left out
    Value(bool v) : type(Type::Bool), f{} { u = v; }
    Value(int v) : type(Type::Int), f{} { i = v; }
    Value(uint8_t v) : type(Type::Int), f{} { i = v; }
    Value(float v) : type(Type::Float), f{v, 0, 0} {}
    Value(double v) : Value(float(v)) {}
    Value(Ref v) : type(Type::Object), f{} { u = v; }
    Value(Name v) : type(Type::Name), f{} { u = v.id; }
    Value(Vector v) : type(Type::Vector), f{v.x, v.y, v.z} {}
    Value(Rotator v) : type(Type::Rotator), r{v.pitch, v.yaw, v.roll} {}
    Value(const char* v) : type(Type::String), f{}, s(v) {}
    Value(std::string v) : type(Type::String), f{}, s(std::move(v)) {}
};
inline const Value kSkip;
bool Write(const Slot& s, const Value& v);

template <class T>
T Get(Ref object, std::string_view path, T none = {}) {
    Read(Look(object, path), none);
    return none;
}
inline bool Set(Ref object, std::string_view path, const Value& v) { return Write(Look(object, path), v); }
int Count(Ref object, std::string_view array);  // of a dynamic array

// changes the default of a class, of the classes below it and of the objects there are that still have the old one, as if the
// map had come with it. For an OnLoad
bool SetDefault(Ref cls, std::string_view path, const Value& v);

// ---- Calling

class Result {
public:
    template <class T>
    T Get(T none = {}) const { return Out<T>("ReturnValue", none); }
    template <class T>
    T Out(const char* parameter, T none = {}) const {  // an out parameter
        if (const Value* v = Find(parameter)) Take(*v, none);
        return none;
    }
    bool ran = false;

private:
    const Value* Find(const char* parameter) const;
    friend Result CallFunction(Ref, Ref, std::initializer_list<Value>);
    static void Take(const Value& v, bool& to) { to = v.u != 0; }
    static void Take(const Value& v, int& to) { to = v.type == Value::Type::Float ? int(v.f[0]) : v.i; }
    static void Take(const Value& v, uint8_t& to) { to = uint8_t(v.i); }
    static void Take(const Value& v, float& to) { to = v.type == Value::Type::Float ? v.f[0] : float(v.i); }
    static void Take(const Value& v, Ref& to) { to = v.u; }
    static void Take(const Value& v, Name& to) { to = Name::Of(v.u); }
    static void Take(const Value& v, Vector& to) { to = {v.f[0], v.f[1], v.f[2]}; }
    static void Take(const Value& v, Rotator& to) { to = {v.r[0], v.r[1], v.r[2]}; }
    static void Take(const Value& v, std::string& to) { to = v.s; }
    std::map<std::string, Value> values_;  // by name in lower case: the engine keeps the case a name was first met in
};

// Script functions, events and the engine's own ("native") functions alike, but not those that are iterators, as AllActors, or
// latent, as Sleep and FinishAnim. Hooks on what is called run too. Script parameters that are left out are 0
Result Call(Ref object, const char* function, std::initializer_list<Value> args = {});
Result CallFunction(Ref object, Ref function, std::initializer_list<Value> args = {});  // that one, as Super.F() does
void GotoState(Ref object, const char* state, const char* label = nullptr);
Ref Spawn(const char* class_name, Ref by, Ref owner, Vector location, Rotator rotation = {});  // 0 if there is no room for it

// ---- Standing in for functions

class Frame {  // one call of a script function
public:
    Ref self = 0;
    Ref function = 0;  // or the state, in a Native

    // parameters and the function's local variables
    template <class T>
    T Get(std::string_view path, T none = {}) const {
        Read(Local(path), none);
        return none;
    }
    bool Set(std::string_view path, const Value& v) { return Write(Local(path), v); }
    Slot Local(std::string_view path) const;

    void Original();               // runs the game's function, or the next Hook on it. Without this it does not run
    void Return(const Value& v);   // the result: after Original() if that runs
    Slot Returned() const;         // what it is now
    bool In(const char* state) const;  // self is in that state

    uint32_t stack = 0, locals = 0, result = 0;  // of the interpreter

private:
    friend struct Runner;
    const std::vector<void (*)(Frame&)>* chain_ = nullptr;
    size_t next_ = 0;
    uint32_t code_ = 0;
};
using Handler = void (*)(Frame&);

// A handler for one function, as a static object: registered before the game starts. Several on one function run in turn, each
// one's Original() being the next. It is for exactly the function named: not for one that replaces it in a state or a class
// below, but for a Super call of it.
struct Hook {
    Hook(const char* path, Handler run);
};

// ---- Changing single statements
//
// The code of a function or a state, as the interpreter has it in memory. find has to be there exactly once, or nothing is
// changed and the log says so. replace is of the same length or shorter, the rest is filled with statements that do nothing;
// append goes behind the end of the code. Written as words with spaces between:
//   1B       a byte, ?? any byte (in find)           i:300 f:1.5   a number of 4 bytes
//   n:Falling   a name                               s:text        text and its closing 0
//   o:EPawn     a class, state or function           p:EPawn.Health   a variable, p:EPawn.Tick.DeltaTime one of a function
//   @84      a place in the code, 2 bytes, hex. @append is where append begins, @next where the code goes on after find
//   cpp:Name    runs the Native of that name, 8 bytes: a statement, or an expression with a result
// ~ in s: is a space, for its _ stays one.
// SC_SCRIPT_DUMP=EPlayerController.s_Carry.Fire,... in the environment writes functions to the log in these words.
// A save made in the middle of a state's code keeps the place it is at: no latent function (Sleep, FinishAnim) in append
struct Patch {
    Patch(const char* path, const char* find, const char* replace, const char* append = "");
    const char *path, *find, *replace, *append;
    enum { Waiting, Done, Refused } state = Waiting;
    uint32_t node = 0;  // what it changed
};
struct Native {
    Native(const char* name, Handler run);  // f.Return for an expression
};

// ---- Moments

struct Moment {
    float seconds;  // since the last one, 0 while the level is paused
    float real;
    bool paused;
};
struct Tick {  // once a frame while a level plays, before its actors move. Not in the main menu
    Tick(void (*run)(const Moment&));
};
struct OnLoad {  // once a class is in memory, before any object of it runs
    OnLoad(const char* class_name, void (*run)(Ref cls));
};
struct OnLevel {  // before the first Tick of a level, and after a checkpoint brought one back
    OnLevel(void (*run)(bool from_save));
};

// ---- Our own variables of an object
//
// Dropped with the object and with the level. With kSaved they are kept beside each save and come back with it: then T holds
// plain numbers alone, no Ref, no Name. [0] is for what belongs to no object
enum Keep { kDropped, kSaved };

class StoreBase {
public:
    StoreBase(const char* key, Keep keep, uint32_t size);
    virtual ~StoreBase() = default;
    void Clear();

protected:
    void* Entry(Ref object, bool make);
    virtual void* New() = 0;

private:
    friend struct Stores;
    struct Item {
        uint32_t name = 0;  // of the object, which another could follow at the same address
        void* value = nullptr;
    };
    virtual void Delete(void* p) = 0;
    const char* key_;
    Keep keep_;
    uint32_t size_;
    std::map<Ref, Item> items_;
    std::map<std::string, std::string> loaded_;  // from a save, until its object is asked for
};

template <class T>
class Store : public StoreBase {
public:
    explicit Store(const char* key, Keep keep = kDropped)  // one that is not plain bytes cannot be kept in a file
        : StoreBase(key, std::is_trivially_copyable_v<T> ? keep : kDropped, uint32_t(sizeof(T))) {}
    T& operator[](Ref object) { return *static_cast<T*>(Entry(object, true)); }
    T* Find(Ref object) { return static_cast<T*>(Entry(object, false)); }

private:
    void* New() override { return new T{}; }
    void Delete(void* p) override { delete static_cast<T*>(p); }
};

// ---- The rest

std::string Printable(std::string s);  // for the log
X86Context& Context();                 // of the running call, for CallGuest

// from the engine's functions that checkpoint.cpp hooks
namespace engine {
void Running(X86Context& ctx, uint32_t engine, float seconds);
void Saved(const std::filesystem::path& file);  // on this computer
void Loading(const std::filesystem::path& file);
void Loaded();
}  // namespace engine

}  // namespace script
