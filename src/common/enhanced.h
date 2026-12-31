// The options of the additions taken from Enhanced SC (MIT, (c) 2026 Joshhhuaaa), each off or as on the console unless its
// default says otherwise. One line makes an option, in the file of the feature that asks for it:
//
//   static enhanced::Option letterbox{"HUD", "letterbox_cinematics", "LETTERBOX IN CINEMATICS", true};
//   ...
//   if (letterbox.On()) ...
//
// That is all: it is then in settings.toml, on the ENHANCED page of the F10 panel and on the tab ENHANCED of the game's own
// Settings. Its place in the section and what the console does, for ALL OPTIONS: ORIGINAL, are in the list in enhanced.cpp;
// without a line there it comes last in its section and its default counts as the console's way.
#pragma once
#include <atomic>
#include <initializer_list>
#include <string>
#include <vector>

#include "app/panel.h"

namespace enhanced {

struct Range {
    int from, to, step = 1;
    const char* unit = "";
};

class Option {  // static objects only
public:
    // section: one of kSections in enhanced.cpp, or a new one, which comes last. key: in settings.toml
    Option(const char* section, const char* key, const char* label, bool standard);  // OFF and ON
    // saved by number: a value added later goes to the end of the list
    Option(const char* section, const char* key, const char* label, std::initializer_list<const char*> values, int standard);
    Option(const char* section, const char* key, const char* label, Range range, int standard);
    Option(const Option&) = delete;
    Option& operator=(const Option&) = delete;

    int Value() const { return value_.load(std::memory_order_relaxed); }  // any thread
    bool On() const { return Value() != 0; }
    void Set(int value);  // kept in range, not saved
    void Restore() { Set(standard_); }
    void Step(int by);    // to the next value and around, and saves
    std::string Text() const;
    int Standard() const { return standard_; }

    const char *const section, *const key, *const label;

private:
    friend void Load(const void* table);
    friend void Save(void* table);
    std::vector<const char*> values_;
    Range range_;
    bool flag_ = false;  // true and false in the file
    int standard_;
    std::atomic<int> value_;
};

void Load(const void* table);  // GameInfo::load and save
void Save(void* table);
void AddTab();                 // from GameInfo::init

// for the game's own Settings, in the page's order: ALL OPTIONS without a section, then the options
std::vector<app::panel::MenuRow> Rows();
void StepRow(const std::string& label, int step);

}  // namespace enhanced
