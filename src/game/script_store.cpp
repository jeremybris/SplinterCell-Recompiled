// Our own variables of the game's objects: see Store in script.h. Beside each save <file>.ext holds the ones to keep:
//   "SCX2", the save's size and hash, the hash of all that follows; then for each: store's key, object's name, value, all with their
// length in 2 bytes.
// It counts for that very save alone. An object of a loaded level is asked for by its name, which the save kept.
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>

#include "core/log.h"
#include "kernel/kernel.h"
#include "script.h"
#include "script_engine.h"

using namespace kernel;
namespace fs = std::filesystem;

namespace script {

struct Stores {
    static std::vector<StoreBase*>& All() {
        static std::vector<StoreBase*> v;
        return v;
    }
    static std::string Collect();
    static bool Spread(const std::string& data);
};

namespace {

constexpr char kMark[] = "SCX2";
constexpr const char* kNoObject = "-";

std::optional<std::string> Contents(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return std::nullopt;
    return std::string(std::istreambuf_iterator<char>(in), {});
}

uint64_t Hash(std::string_view s) {
    uint64_t hash = 0xCBF29CE484222325ull;
    for (const char c : s) hash = (hash ^ uint8_t(c)) * 0x100000001B3ull;
    return hash;
}
std::string Head(const std::string& save, std::string_view values) {
    const uint64_t hash = Hash(save), size = save.size(), ours = Hash(values);
    std::string s(kMark, 4);
    s.append(reinterpret_cast<const char*>(&size), 8).append(reinterpret_cast<const char*>(&hash), 8).append(reinterpret_cast<const char*>(&ours), 8);
    return s;
}

void Put(std::string& to, std::string_view s) {
    const uint16_t n = uint16_t(s.size());
    to.append(reinterpret_cast<const char*>(&n), 2).append(s.substr(0, n));
}
bool Take(std::string_view& from, std::string& s) {
    uint16_t n;
    if (from.size() < 2) return false;
    std::memcpy(&n, from.data(), 2);
    if (from.size() < size_t(n) + 2) return false;
    s = from.substr(2, n);
    from.remove_prefix(size_t(n) + 2);
    return true;
}

std::string NameFor(Ref object) { return object ? Name::Of(R32(object + kName)).Text() : kNoObject; }

fs::path Beside(const fs::path& file) { return fs::path(file) += ".ext"; }

}  // namespace

StoreBase::StoreBase(const char* key, Keep keep, uint32_t size) : key_(key), keep_(keep), size_(size) { Stores::All().push_back(this); }

void StoreBase::Clear() {
    for (auto& [object, item] : items_) Delete(item.value);
    items_.clear();
    loaded_.clear();
}

void* StoreBase::Entry(Ref object, bool make) {
    const uint32_t name = object ? R32(object + kName) : 0;
    auto it = items_.find(object);
    if (it != items_.end() && it->second.name != name) {  // another object is there now
        Delete(it->second.value);
        items_.erase(it);
        it = items_.end();
    }
    if (it != items_.end()) return it->second.value;
    const auto saved = loaded_.empty() ? loaded_.end() : loaded_.find(Lower(NameFor(object)));
    if (saved == loaded_.end() && !make) return nullptr;
    void* value = New();
    if (saved != loaded_.end()) {
        std::memcpy(value, saved->second.data(), size_);
        loaded_.erase(saved);
    }
    items_[object] = {name, value};
    return value;
}

std::string Stores::Collect() {
    std::string s;
    for (StoreBase* store : All()) {
        if (store->keep_ != kSaved) continue;
        auto put = [&](const std::string& object, std::string_view value) {
            Put(s, store->key_);
            Put(s, object);
            Put(s, value);
        };
        const std::vector<Ref> actors = Actors("Actor");
        for (const auto& [object, item] : store->items_) {
            // gone since, or another one in its place
            if (object && (std::find(actors.begin(), actors.end(), object) == actors.end() || R32(object + kName) != item.name)) continue;
            put(Lower(NameFor(object)), {static_cast<const char*>(item.value), store->size_});
        }
        for (const auto& [object, value] : store->loaded_) put(object, value);
    }
    return s;
}

bool Stores::Spread(const std::string& data) {
    std::string_view rest = data;
    std::string key, object, value;
    while (!rest.empty()) {
        if (!Take(rest, key) || !Take(rest, object) || !Take(rest, value)) return false;
        for (StoreBase* store : All())
            if (store->keep_ == kSaved && key == store->key_ && value.size() == store->size_) store->loaded_[object] = value;
    }
    return true;
}

void ClearStores() {
    for (StoreBase* s : Stores::All()) s->Clear();
}

namespace engine {

void Saved(const fs::path& file) {
    const fs::path at = Beside(file);
    std::error_code ec;
    const std::string values = Stores::Collect();
    if (values.empty()) {
        fs::remove(at, ec);
        return;
    }
    const auto save = Contents(file);
    if (!save) return;
    const std::string all = Head(*save, values) + values;
    std::ofstream out(at, std::ios::binary);
    out.write(all.data(), std::streamsize(all.size()));
    out.close();
    if (out) LOGI("script: %d bytes of our own beside the save", int(values.size()));
    else LOGE("script: our own values are not saved");
}

void Loading(const fs::path& file) {
    ClearStores();
    const auto ours = Contents(Beside(file)), save = ours ? Contents(file) : std::nullopt;
    if (!ours || !save) return;
    constexpr size_t kHead = 4 + 8 + 8 + 8;
    const std::string values = ours->size() > kHead ? ours->substr(kHead) : std::string();
    if (ours->compare(0, kHead, Head(*save, values)) != 0) return LOGW("script: the values beside this save are damaged or another save's");
    if (!Stores::Spread(values)) LOGE("script: the values beside this save are not whole");
    else LOGI("script: %d bytes of our own come back with the save", int(values.size()));
}

}  // namespace engine

}  // namespace script
