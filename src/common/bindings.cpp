#include "common/bindings.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <iterator>

#include <toml++/toml.hpp>

#include "app/app.h"
#include "app/panel.h"
#include "common/controls.h"

namespace bindings {

namespace {

// Windows' codes, for Linux too
enum : int { kLmb = 1, kRmb = 2, kMmb = 4, kBackspace = 8, kTab = 9, kEnter = 13, kEscape = 27, kSpace = 32, kLeftKey = 37, kUpKey = 38,
             kRightKey = 39, kDownKey = 40, kDelete = 46, kF1 = 0x70, kF3 = 0x72, kF4 = 0x73, kF10 = 0x79, kLShift = 0xA0,
             kLCtrl = 0xA2, kF2 = 0x71 };

constexpr Action kTable[] = {
    {"forward", "MOVE FORWARD", kMove, {'W', kUpKey}},
    {"back", "MOVE BACK", kMove + 1, {'S', kDownKey}},
    {"left", "MOVE LEFT", kMove + 2, {'A', kLeftKey}},
    {"right", "MOVE RIGHT", kMove + 3, {'D', kRightKey}},
    {"faster", "WALK FASTER", kFaster, {kWheelUp, 0}},
    {"slower", "WALK SLOWER", kSlower, {kWheelDown, 0}},
    {"jump", "JUMP / SCOPE", 3, {kSpace, kLShift}},
    {"crouch", "CROUCH", 1, {'C', kLCtrl}},
    {"interact", "INTERACT", 0, {'E', kEnter}},
    {"weapon", "DRAW / HOLSTER WEAPON", 2, {'F', kMmb}},
    {"fire", "FIRE / USE", 7, {kLmb, 0}},
    {"alt_fire", "SECOND FIRE", 6, {kRmb, 0}},
    {"reload", "RELOAD", 5, {'R', 0}},
    {"back_to_wall", "BACK TO WALL", 5, {'Q', 0}},
    {"fire_mode", "RATE OF FIRE", kButtons + 6, {'V', 0}},
    {"quick_inventory", "QUICK INVENTORY (HOLD)", 4, {kTab, 'G'}},
    {"night_vision", "NIGHT VISION", kButtons + 2, {'1', 'N'}},
    {"thermal_vision", "THERMAL VISION", kButtons + 3, {'2', 'T'}},
    {"reset_camera", "RESET CAMERA", kButtons + 7, {'Z', 0}},
    {"look_up", "LOOK UP", kLook, {'I', 0}},
    {"look_down", "LOOK DOWN", kLook + 1, {'K', 0}},
    {"look_left", "LOOK LEFT", kLook + 2, {'J', 0}},
    {"look_right", "LOOK RIGHT", kLook + 3, {'L', 0}},
    {"pause", "PAUSE", kStart, {kEscape, 'P'}},
    {"controller_page", "CONTROLLER PICTURE", kButtons + 5, {kF1, 0}},
    {"toggle_textures", "TEXTURE REPLACEMENT ON / OFF", kTextures, {0, 0}},
    {"previous_gadget", "PREVIOUS GADGET", kPreviousGadget, {'4', 0}},
    {"next_gadget", "NEXT GADGET", kNextGadget, {'5', 0}},
    {"whistle", "WHISTLE", kWhistle, {'H', 0}},
    {"scope", "SCOPE", kScope, {'X', 0}},
    {"toggle_hud", "SHOW / HIDE HUD", kHud, {kF2, 0}},
    {"still_camera", "CAMERA STANDS STILL", kStillCamera, {0, 0}},
};
constexpr int kCount = int(std::size(kTable));

struct Name {
    int vk;
    const char* name;
};
constexpr Name kNames[] = {
    {kLmb, "LMB"}, {kRmb, "RMB"}, {kMmb, "MMB"}, {5, "MOUSE4"}, {6, "MOUSE5"}, {kWheelUp, "WHEEL UP"}, {kWheelDown, "WHEEL DOWN"},
    {kSpace, "SPACE"}, {kEnter, "ENTER"}, {kEscape, "ESC"}, {kBackspace, "BACKSPACE"}, {kTab, "TAB"}, {kLShift, "LSHIFT"},
    {0xA1, "RSHIFT"}, {kLCtrl, "LCTRL"}, {0xA3, "RCTRL"}, {0xA4, "LALT"}, {0xA5, "RALT"}, {0x14, "CAPSLOCK"},
    {kUpKey, "UP"}, {kDownKey, "DOWN"}, {kLeftKey, "LEFT"}, {kRightKey, "RIGHT"}, {45, "INSERT"}, {kDelete, "DELETE"},
    {36, "HOME"}, {35, "END"}, {33, "PAGE UP"}, {34, "PAGE DOWN"},
    {0x70, "F1"}, {0x71, "F2"}, {0x74, "F5"}, {0x75, "F6"}, {0x76, "F7"}, {0x77, "F8"}, {0x78, "F9"}, {0x7A, "F11"}, {0x7B, "F12"},
    {0x60, "NUM 0"}, {0x61, "NUM 1"}, {0x62, "NUM 2"}, {0x63, "NUM 3"}, {0x64, "NUM 4"}, {0x65, "NUM 5"}, {0x66, "NUM 6"},
    {0x67, "NUM 7"}, {0x68, "NUM 8"}, {0x69, "NUM 9"}, {0x6A, "NUM *"}, {0x6B, "NUM +"}, {0x6D, "NUM -"}, {0x6E, "NUM ."}, {0x6F, "NUM /"},
    {0xBA, "SEMICOLON"}, {0xBB, "EQUALS"}, {0xBC, "COMMA"}, {0xBD, "MINUS"}, {0xBE, "PERIOD"}, {0xBF, "SLASH"}, {0xC0, "BACKTICK"},
    {0xDB, "LBRACKET"}, {0xDC, "BACKSLASH"}, {0xDD, "RBRACKET"}, {0xDE, "QUOTE"}, {0xDF, "OEM 8"}, {0xE2, "ISO KEY"}, {0xC1, "ABNT 1"}, {0xC2, "ABNT 2"},
};

// read by the game thread, written by the panel's and before the start
std::atomic<int> g_keys[kCount][2];

void Restore() {
    for (int i = 0; i < kCount; ++i)
        for (int s = 0; s < 2; ++s) g_keys[i][s] = kTable[i].keys[s];
}
const bool g_ready = (Restore(), true);  // without a settings file there is no Load

// the key's name in settings.toml, empty for one that has none there
std::string SavedName(int vk) {
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) return std::string(1, char(vk));
    for (const Name& n : kNames)
        if (n.vk == vk) return n.name;
    return {};
}

bool Bindable(int vk) { return !SavedName(vk).empty(); }

void Bind(int action, int slot, int vk) {
    if (vk && g_keys[action][1 - slot] == vk) g_keys[action][1 - slot] = 0;
    g_keys[action][slot] = vk;
    app::Save();
}

// ---- The page

int g_capture = -1, g_slot = 0;  // the action that waits for a key
bool g_armed = false;            // the key that began it is up again
bool g_settling = false;         // the answer is still down
std::atomic<bool> g_capturing{false};
std::atomic<int64_t> g_drawn_ms{-10000};  // the page, last

int64_t NowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

int Pressed() {
    for (int vk = 1; vk < 256; ++vk)
        if (Bindable(vk) && controls::KeyDown(vk)) return vk;
    return 0;
}

void PollCapture() {
    // the page was left meanwhile, by a click on another tab or by the controller: nothing waits any more
    static int last_frame = -1;
    const int frame = ImGui::GetFrameCount();
    if (frame != last_frame + 1) g_capture = -1, g_settling = false;
    last_frame = frame;
    const int vk = Pressed();
    if (g_settling && !vk) g_settling = false;
    if (g_capture >= 0) {
        if (!g_armed) g_armed = !vk;
        else if (vk) {
            if (vk != kEscape || kTable[g_capture].target == kStart) Bind(g_capture, g_slot, vk);
            g_capture = -1;
            g_settling = true;
        }
    }
    const bool busy = g_capture >= 0 || g_settling;
    g_capturing = busy;
    g_drawn_ms = NowMs();
    // or an arrow key for an answer would move on to another box as well; the panel sets it again each frame
    if (busy) ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
}

void BindRow(int action) {
    using namespace app::panel;
    const RowBox row = MeasureRow();
    const float gap = ImGui::GetStyle().ItemSpacing.x, w = (row.block_w - gap) / 2;
    ImGui::PushID(action);
    RowLabel(row, kTable[action].label);
    for (int s = 0; s < 2; ++s) {
        const float x = row.row_x + row.row_w - row.block_w + float(s) * (w + gap);
        const bool waits = g_capture == action && g_slot == s;
        ImGui::SetCursorPos(ImVec2(x, row.row_y));
        ImGui::PushID(s);
        const bool picked = ImGui::InvisibleButton("##key", ImVec2(w, row.row_h));
        const bool lit = waits || ImGui::IsItemFocused() || ImGui::IsItemHovered();
        if (!g_capturing) {
            if (picked) g_capture = action, g_slot = s, g_armed = false;
            else if (ImGui::IsItemClicked(ImGuiMouseButton_Right) || (ImGui::IsItemFocused() && ImGui::IsKeyPressed(ImGuiKey_Delete, false)))
                Bind(action, s, 0);
        }
        ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                                                  ImGui::GetColorU32(lit ? ImGuiCol_Header : ImGuiCol_FrameBg));
        const std::string text = waits ? "PRESS A KEY" : g_keys[action][s] ? KeyName(g_keys[action][s]) : "-";
        ImGui::SetCursorPos(ImVec2(x + std::max((w - ImGui::CalcTextSize(text.c_str()).x) * 0.5f, 0.0f), row.row_y));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(text.c_str());
        ImGui::PopID();
    }
    ImGui::PopID();
    EndRow(row);
}

void DrawPage() {
    PollCapture();
    app::panel::Section("KEYBOARD AND MOUSE IN PLAY");
    for (int i = 0; i < kCount; ++i) BindRow(i);
    app::panel::SetHint(g_capture >= 0 ? "Press the new key    Esc: leave it" : "Enter or A: change    Delete: clear");
}

}  // namespace

static_assert(kCount == kActions);

const Action& Get(int action) { return kTable[std::clamp(action, 0, kCount - 1)]; }
int Key(int action, int slot) { return g_keys[action][slot].load(std::memory_order_relaxed); }

std::string KeyName(int vk) {
#ifdef _WIN32
    // the signs beside the letters are others on other keyboards
    if (vk >= 0xBA && vk <= 0xE2) {
        const UINT c = MapVirtualKeyW(UINT(vk), MAPVK_VK_TO_CHAR) & 0x7FFF;
        if (c > ' ' && c < 0x7F) return std::string(1, char(c));
    }
#endif
    return SavedName(vk);
}

std::string KeyFor(int target) {
    for (int i = 0; i < kCount; ++i)
        for (int s = 0; s < 2 && kTable[i].target == target; ++s)
            if (g_keys[i][s]) return KeyName(g_keys[i][s]);
    return {};
}

int KeyByName(const std::string& given) {
    std::string name = given;  // someone may have written it by hand
    for (char& c : name) c = c >= 'a' && c <= 'z' ? char(c - 32) : c;
    if (name.size() == 1 && ((name[0] >= '0' && name[0] <= '9') || (name[0] >= 'A' && name[0] <= 'Z'))) return name[0];
    for (const Name& n : kNames)
        if (name == n.name) return n.vk;
    return 0;
}

bool Capturing() { return g_capturing && app::panel::IsOpen() && NowMs() - g_drawn_ms < 250; }

void Load(const void* table) {
    Restore();
    const toml::table* keys = (*static_cast<const toml::table*>(table))["keys"].as_table();
    if (!keys) return;
    for (int i = 0; i < kCount; ++i) {
        const toml::array* set = (*keys)[kTable[i].id].as_array();
        if (!set) continue;
        for (int s = 0; s < 2; ++s) {
            const std::string name = size_t(s) < set->size() ? (*set)[size_t(s)].value_or(std::string()) : std::string();
            g_keys[i][s] = KeyByName(name);
        }
    }
    // the actions that came later must not take a key from one the player has put it on
    for (int i = 0; i < kCount; ++i) {
        if (kTable[i].target < kPreviousGadget || keys->contains(kTable[i].id)) continue;
        for (int s = 0; s < 2; ++s)
            for (int other = 0; other < kCount; ++other)
                if (keys->contains(kTable[other].id) && (g_keys[other][0] == g_keys[i][s] || g_keys[other][1] == g_keys[i][s])) g_keys[i][s] = 0;
    }
}

// what differs from the defaults
void Save(void* table) {
    toml::table keys;
    for (int i = 0; i < kCount; ++i) {
        if (g_keys[i][0] == kTable[i].keys[0] && g_keys[i][1] == kTable[i].keys[1]) continue;
        toml::array set;
        for (int s = 0; s < 2; ++s) set.push_back(SavedName(g_keys[i][s]));
        keys.insert(kTable[i].id, set);
    }
    if (!keys.empty()) static_cast<toml::table*>(table)->insert("keys", keys);
}

void AddTab() {
    app::panel::AddTab({"CONTROLS", DrawPage, [] {
                            Restore();
                            app::Save();
                        }});
}

}  // namespace bindings
