#include "profile_file.h"

#include <cstring>
#include <cstdlib>
#include <fstream>
#include <map>
#include <system_error>

#include "core/log.h"
#include "kernel/kernel.h"
#include "script.h"

using namespace kernel;
namespace fs = std::filesystem;

namespace profile_file {
namespace {

// a player's information, and the controller's way to it
constexpr uint32_t kName = 0x288, kFolder = 0x384, kInfo = 0x764;

fs::path g_stem;
bool g_known = false;
bool g_early = false;  // found by the name alone, before the player's information was there
std::map<std::string, std::string> g_values;

std::string String(uint32_t at) {
    std::string s;
    uint32_t p = R32(at + 4) ? R32(at) : 0;
    for (uint16_t c; p && s.size() < 1000; p += 2) {
        std::memcpy(&c, HostPtr(p), 2);
        if (!c) break;
        s += c < 256 ? char(c) : '?';
    }
    return s;
}

fs::path StemOf(uint32_t info) {
    if (!info) return {};
    const std::string folder = String(info + kFolder), name = String(info + kName);
    if (folder.empty() || name.empty()) return {};
    return ResolvePath("\\??\\" + folder + name, 0);
}

// While a level begins the player's information is still empty, but the player's name is known, and where its .esc is found is
// its folder
fs::path Early() {
    std::string name = LevelOptions();
    const size_t at = name.find("PLAYERNAME=");
    if (at == std::string::npos) return {};
    name = name.substr(at + 11);
    name = name.substr(0, name.find_first_of(" ?\\/:"));
    if (name.empty()) return {};
    std::error_code ec;
    for (const auto& folder : fs::directory_iterator(fs::path(ResolvePath("\\??\\U:\\x", 0)).parent_path(), ec))
        if (fs::exists(folder.path() / (name + ".esc"), ec)) return folder.path() / name;
    return {};
}

fs::path With(fs::path p, const char* ending) { return p += ending; }

void Read() {
    g_values.clear();
    if (g_stem.empty()) return;
    std::ifstream in(With(g_stem, ".esc"), std::ios::binary);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (const size_t at = line.find('='); at != std::string::npos && at) g_values[line.substr(0, at)] = line.substr(at + 1);
    }
}

void Look() {
    if (!g_known || g_early || g_stem.empty()) Use(0);  // the player's information comes a little later than the player
}

// From the main menu behind a level another profile can load its save of the same level: the program runs on then
script::OnLevel g_level{[](bool) { Use(0); }};

}  // namespace

void Use(uint32_t info) {
    if (!info) {
        const script::Ref player = script::Player();
        info = player ? R32(player + kInfo) : 0;
    }
    fs::path stem = StemOf(info);
    if (!stem.empty()) g_early = false;
    else if (g_stem.empty()) g_early = !(stem = Early()).empty();
    if (g_known && stem == g_stem) return;
    if (stem.empty() && g_known) return;
    g_known = true;
    g_stem = stem;
    if (!stem.empty()) Read();
}

std::string LevelOptions() {
    constexpr uint32_t kLevel = 0x60, kOptions = 0xD0;  // of an actor, of a level
    const script::Ref info = script::Level(), level = info ? R32(info + kLevel) : 0;
    return level ? String(level + kOptions) : std::string();
}

void Fresh() {
    g_values.clear();
    if (g_stem.empty()) return;
    std::error_code ec;
    fs::remove(With(g_stem, ".esc"), ec);
}

fs::path Stem() {
    Look();
    return g_stem;
}

std::string Get(const std::string& key, const std::string& none) {
    Look();
    const auto it = g_values.find(key);
    return it == g_values.end() ? none : it->second;
}

int Number(const std::string& key, int none) {
    const std::string s = Get(key);
    return s.empty() ? none : std::atoi(s.c_str());
}

void Set(const std::string& key, const std::string& value) {
    Look();
    if (value.empty()) g_values.erase(key);
    else g_values[key] = value;
}
void Set(const std::string& key, int value) { Set(key, std::to_string(value)); }

bool Save() {
    Look();
    if (g_stem.empty()) return false;
    // a whole new file takes the old one's place, so that a crash or a full disk cannot spoil what there is
    const fs::path file = With(g_stem, ".esc"), fresh = With(g_stem, ".esc.new");
    std::error_code ec;
    {
        std::ofstream out(fresh, std::ios::binary);
        for (const auto& [key, value] : g_values) out << key << '=' << value << '\n';
        out.close();
        if (!out) ec = std::make_error_code(std::errc::io_error);
    }
    if (!ec) fs::rename(fresh, file, ec);
    if (!ec) return true;
    LOGE("profile: %s not written, %s", file.filename().string().c_str(), ec.message().c_str());
    std::error_code ignored;
    fs::remove(fresh, ignored);
    return false;
}

}  // namespace profile_file
