#include "common/mouse.h"

#ifdef _WIN32
#include <windows.h>
#include <windowsx.h>
#else
#include "app/app.h"
#endif

#include <atomic>
#include <chrono>
#include <mutex>

#include "app/panel.h"
#include "common/controls.h"

namespace mouse {

uint32_t sensitivity = 100, vertical = 100, aim = 100, scope = 100;
bool invert_x = false, invert_y = false;

namespace {

constexpr int64_t kPlayMs = 250;  // a menu or a load has begun when the look has not run for this long
std::atomic<int64_t> g_looked{-10000};
std::mutex g_lock;
float g_dx = 0, g_dy = 0;

int64_t NowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

#ifdef _WIN32
HWND g_hwnd = nullptr;
bool g_held = false;  // window thread: the cursor is hidden and kept in the window

bool Wanted() { return g_hwnd && GetForegroundWindow() == g_hwnd && !app::panel::IsOpen() && InPlay(); }

void Hold(bool on) {
    if (on) {
        RECT r, cur;
        GetClientRect(g_hwnd, &r);
        MapWindowPoints(g_hwnd, nullptr, reinterpret_cast<POINT*>(&r), 2);
        if (!GetClipCursor(&cur) || !EqualRect(&r, &cur)) ClipCursor(&r);
    }
    if (on == g_held) return;
    g_held = on;
    if (!on) ClipCursor(nullptr);
}
#endif

}  // namespace

void Looked() { g_looked = NowMs(); }
bool InPlay() { return NowMs() - g_looked < kPlayMs; }

void Add(float dx, float dy) {
    std::lock_guard lock(g_lock);
    g_dx += dx;
    g_dy += dy;
}

void Take(float& dx, float& dy) {
    std::lock_guard lock(g_lock);
    dx = g_dx;
    dy = g_dy;
    g_dx = g_dy = 0;
}

#ifdef _WIN32
void Start(void* hwnd) {
    g_hwnd = static_cast<HWND>(hwnd);
    RAWINPUTDEVICE d{1, 2, 0, g_hwnd};  // generic desktop page, mouse
    RegisterRawInputDevices(&d, 1, sizeof(d));
    SetTimer(g_hwnd, 0x6E5, 100, nullptr);  // the cursor goes free in a menu even when the mouse rests
}

bool Message(uint32_t msg, uintptr_t wp, intptr_t lp, intptr_t* result) {
    if (!g_hwnd) return false;
    if (msg == WM_MOUSEWHEEL && !app::panel::IsOpen()) controls::Wheel(float(GET_WHEEL_DELTA_WPARAM(wp)) / WHEEL_DELTA);
    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) controls::LeftButton(true);
    if (msg == WM_LBUTTONUP) controls::LeftButton(false);
    if (msg == WM_MOUSEMOVE) {  // sent now and then for a mouse at rest too
        static LPARAM last = -1;
        if (last != -1 && lp != last) controls::MouseUsed();
        last = lp;
    }
    if (msg == WM_TIMER || msg == WM_KILLFOCUS) Hold(msg == WM_TIMER && Wanted());
    if (msg == WM_SETCURSOR && g_held && LOWORD(lp) == HTCLIENT) {
        SetCursor(nullptr);
        *result = TRUE;
        return true;
    }
    if (msg != WM_INPUT) return false;
    RAWINPUT ri;
    UINT size = sizeof(ri);
    if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_INPUT, &ri, &size, sizeof(RAWINPUTHEADER)) == UINT(-1)) return false;
    if (ri.header.dwType != RIM_TYPEMOUSE) return false;
    bool on = Wanted();
    Hold(on);
    if (on && !(ri.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
        Add(float(ri.data.mouse.lLastX), float(ri.data.mouse.lLastY));
        if (ri.data.mouse.lLastX || ri.data.mouse.lLastY) controls::MouseUsed();
    }
    return false;
}

bool Cursor(int& x, int& y, int& w, int& h, bool any) {
    RECT r;
    POINT at{};
    if (!g_hwnd || !GetClientRect(g_hwnd, &r) || r.right <= 0 || r.bottom <= 0) return false;
    w = r.right, h = r.bottom;
    if (any) return true;
    if (GetForegroundWindow() != g_hwnd || !GetCursorPos(&at) || !ScreenToClient(g_hwnd, &at) || !PtInRect(&r, at)) return false;
    x = at.x, y = at.y;
    return true;
}
#else
void Start(void*) {
    app::SetMouseLook({.wanted = [] { return !app::panel::IsOpen() && InPlay(); }, .motion = Add,
                       .used = controls::MouseUsed, .wheel = [](float n) { if (!app::panel::IsOpen()) controls::Wheel(n); },
                       .left = controls::LeftButton});
}
bool Message(uint32_t, uintptr_t, intptr_t, intptr_t*) { return false; }
bool Cursor(int& x, int& y, int& w, int& h, bool any) { return app::CursorAt(x, y, w, h) || any; }
#endif

}  // namespace mouse
