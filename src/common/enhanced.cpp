#include "common/enhanced.h"

#include <algorithm>
#include <cstring>
#include <iterator>

#include <imgui_internal.h>
#include <toml++/toml.hpp>

#include "app/app.h"

namespace enhanced {

namespace {

constexpr const char* kSections[] = {"GAMEPLAY", "DIFFICULTY", "WEAPONS", "GADGETS", "CONTROLS", "HUD", "MENUS", "SOUND"};  // their order on the page

// The options in their order within a section, what belongs together side by side, and the value with which the game is as on
// the console
constexpr int kKeep = -1;  // no part of ALL OPTIONS
struct Known {
    const char* key;
    int original;
};
constexpr Known kKnown[] = {
    // GAMEPLAY
    {"door_box_gadgets", 0},
    {"random_locks", 0},
    {"lists_pause", 1},
    {"near_misses", 0},
    {"later_briefings", 0},
    {"mission_statistics", 0},
    {"achievements", 0},
    {"achievement_notices", 0},
    {"unlock_levels", 0},
    // DIFFICULTY
    {"new_profile_rules", kKeep},
    // WEAPONS
    {"burst_fire", 0},
    {"scope_zoom_levels", 0},
    {"ps2_pistol_accuracy", 0},
    {"shell_cases", 0},  // 3 seconds
    // GADGETS
    {"binoculars", 0},
    {"whistle", 0},
    {"thermal_everywhere", 0},
    {"optic_cable_visions", 0},
    {"laser_mic_visions", 0},
    {"laser_mic_zoom", 0},
    {"camera_jammer_lock", 0},
    {"diversion_noise_on_x", 0},
    {"wall_mine_delay", 0},  // 1.75 seconds
    {"gadget_damage_on_hard", 0},
    // CONTROLS
    {"controller_layout", 0},
    {"controller_sensitivity", 50},
    {"starting_speed", 5},
    {"normalize_movement", 0},
    {"crouch_drops", 0},
    {"toggle_wall_aim", 0},
    {"toggle_quick_inventory", 0},
    // HUD
    {"show_hud", 1},
    {"show_life_bar", 1},
    {"horizontal_life_bar", 0},
    {"show_stealth_meter", 1},
    {"show_items", 1},
    {"show_current_gadget", 0},
    {"show_goal", 1},
    {"show_keypad_code", 0},
    {"show_mission_news", 1},
    {"show_messages", 1},
    {"show_alarms", 0},
    {"show_timer", 1},
    {"show_interactions", 1},
    {"interactions_top_down", 0},
    {"inventory_all_groups", 0},
    {"show_crosshair", 1},
    {"show_scope", 1},
    {"persistent_hud", 0},
    {"letterbox_cinematics", 1},
    // MENUS
    {"mission_failed_menu", 0},
    {"data_stick_view", 0},
    {"menu_idle_videos", 1},
    // SOUND
    {"alert_sound", 1},
};

std::vector<Option*>& All() {  // filled by static objects in any order
    static std::vector<Option*> v;
    return v;
}

size_t Place(const char* section) {
    size_t i = 0;
    while (i < std::size(kSections) && std::strcmp(kSections[i], section)) ++i;
    return i;
}

size_t Place(const Option* o) {  // in kKnown
    size_t i = 0;
    while (i < std::size(kKnown) && std::strcmp(kKnown[i].key, o->key)) ++i;
    return i;
}

int Original(const Option* o) {
    const size_t i = Place(o);
    return i < std::size(kKnown) ? kKnown[i].original : o->Standard();
}

const std::vector<Option*>& Sorted() {
    static const std::vector<Option*> v = [] {
        std::vector<Option*> s = All();
        std::stable_sort(s.begin(), s.end(), [](const Option* a, const Option* b) {
            const size_t x = Place(a->section), y = Place(b->section);
            if (x != y) return x < y;
            if (const int name = std::strcmp(a->section, b->section)) return name < 0;
            const size_t m = Place(a), n = Place(b);
            return m != n ? m < n : std::strcmp(a->label, b->label) < 0;  // whatever order the files were linked in
        });
        return s;
    }();
    return v;
}

// ---- ALL OPTIONS, as the mod's presets: it shows with which one the options agree

enum Preset { kEnhanced, kOriginal, kCustom };
constexpr const char* kPresets[] = {"ENHANCED", "ORIGINAL", "CUSTOM"};
constexpr const char* kAllOptions = "ALL OPTIONS";
std::vector<int> g_custom;  // the player's own mixture, to come back to while the program runs

int ValueIn(const Option* o, Preset p) { return p == kEnhanced ? o->Standard() : Original(o); }

Preset Now() {
    for (const Preset p : {kEnhanced, kOriginal})
        if (std::all_of(All().begin(), All().end(), [p](const Option* o) { return Original(o) == kKeep || o->Value() == ValueIn(o, p); })) return p;
    return kCustom;
}

void StepPreset(int by) {
    const Preset now = Now();
    if (now == kCustom) {
        g_custom.clear();
        for (const Option* o : All()) g_custom.push_back(o->Value());
    }
    const Preset to = Preset(app::panel::Wrap(now, by, g_custom.empty() ? 2 : 3));
    for (size_t i = 0; i < All().size(); ++i)
        if (Option* o = All()[i]; Original(o) != kKeep) o->Set(to == kCustom ? g_custom[i] : ValueIn(o, to));
    app::Save();
}

void DrawPage() {
    // sixty rows: up and down go faster the longer they are held. The panel sets the rate anew before each picture
    ImGuiIO& io = ImGui::GetIO();
    const float held = std::max(ImGui::GetKeyData(ImGuiKey_UpArrow)->DownDuration, ImGui::GetKeyData(ImGuiKey_DownArrow)->DownDuration);
    if (held > 1.0f) io.KeyRepeatRate = held > 2.0f ? 0.03f : 0.05f;

    if (const int step = app::panel::OptionRow(kAllOptions, kPresets[Now()])) StepPreset(step);
    const char* section = "";
    for (Option* o : Sorted()) {
        if (std::strcmp(o->section, section)) app::panel::Section(section = o->section);
        if (const int step = app::panel::OptionRow(o->label, o->Text().c_str())) o->Step(step);
    }
}

}  // namespace

Option::Option(const char* section_, const char* key_, const char* label_, std::initializer_list<const char*> values, int standard)
    : section(section_), key(key_), label(label_), values_(values), range_{0, int(values.size()) - 1}, standard_(standard), value_(standard) {
    All().push_back(this);
}
Option::Option(const char* section_, const char* key_, const char* label_, bool standard) : Option(section_, key_, label_, {"OFF", "ON"}, standard) {
    flag_ = true;
}
Option::Option(const char* section_, const char* key_, const char* label_, Range range, int standard)
    : section(section_), key(key_), label(label_), range_(range), standard_(standard), value_(standard) {
    All().push_back(this);
}

void Option::Set(int value) { value_ = std::clamp(value, range_.from, range_.to); }

void Option::Step(int by) {
    value_ = app::panel::StepRange(Value(), range_.from, range_.to, range_.step, by);
    app::Save();
}

std::string Option::Text() const { return values_.empty() ? std::to_string(Value()) + range_.unit : values_[size_t(Value())]; }

void Load(const void* table) {
    const toml::table& t = *static_cast<const toml::table*>(table);
    for (Option* o : All()) {
        const auto node = t[o->key];
        o->Set(node.is_boolean() ? int(node.value_or(false)) : int(node.value_or(int64_t(o->standard_))));
    }
}

void Save(void* table) {
    toml::table& t = *static_cast<toml::table*>(table);
    for (const Option* o : All()) {
        if (o->flag_) t.insert_or_assign(o->key, o->On());
        else t.insert_or_assign(o->key, int64_t(o->Value()));
    }
}

void AddTab() {
    app::panel::AddTab({"ENHANCED", DrawPage, [] {
                            for (Option* o : All()) o->Restore();
                            app::Save();
                        }});
}

std::vector<app::panel::MenuRow> Rows() {
    std::vector<app::panel::MenuRow> rows = {{"", kAllOptions, kPresets[Now()]}};
    for (const Option* o : Sorted()) rows.push_back({o->section, o->label, o->Text()});
    return rows;
}

void StepRow(const std::string& label, int step) {
    if (label == kAllOptions) return StepPreset(step);
    for (Option* o : Sorted())
        if (label == o->label) return o->Step(step);
}

}  // namespace enhanced
