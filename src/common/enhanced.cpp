#include "common/enhanced.h"

#include <algorithm>
#include <cstring>
#include <iterator>

#include <toml++/toml.hpp>

#include "app/app.h"

namespace enhanced {

namespace {

constexpr const char* kSections[] = {"GAMEPLAY", "DIFFICULTY", "WEAPONS", "GADGETS", "CONTROLS", "HUD", "MENUS", "SOUND"};  // their order on the page

std::vector<Option*>& All() {  // filled by static objects in any order
    static std::vector<Option*> v;
    return v;
}

size_t Place(const char* section) {
    size_t i = 0;
    while (i < std::size(kSections) && std::strcmp(kSections[i], section)) ++i;
    return i;
}

const std::vector<Option*>& Sorted() {
    static const std::vector<Option*> v = [] {
        std::vector<Option*> s = All();
        std::stable_sort(s.begin(), s.end(), [](const Option* a, const Option* b) {
            const size_t x = Place(a->section), y = Place(b->section);
            if (x != y) return x < y;
            const int name = std::strcmp(a->section, b->section);
            return name ? name < 0 : std::strcmp(a->label, b->label) < 0;  // whatever order the files were linked in
        });
        return s;
    }();
    return v;
}

void DrawPage() {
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
    std::vector<app::panel::MenuRow> rows;
    for (const Option* o : Sorted()) rows.push_back({o->section, o->label, o->Text()});
    return rows;
}

void StepRow(const std::string& label, int step) {
    for (Option* o : Sorted())
        if (label == o->label) return o->Step(step);
}

}  // namespace enhanced
