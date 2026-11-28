#include "input.hpp"

#include <algorithm>

std::wstring InputName(int id) {
    switch (id) {
    case MouseLeft: return L"LMB";
    case MouseRight: return L"RMB";
    case MouseMiddle: return L"MMB";
    case MouseX1: return L"M4";
    case MouseX2: return L"M5";
    case WheelUp: return L"MWU";
    case WheelDown: return L"MWD";
    case VK_LSHIFT: case VK_RSHIFT: return L"Shift";
    case VK_LCONTROL: case VK_RCONTROL: return L"Ctrl";
    case VK_LMENU: return L"Alt";
    case VK_RMENU: return L"AltGr";
    case VK_LWIN: case VK_RWIN: return L"Win";
    case VK_SPACE: return L"Space";
    case VK_RETURN: return L"Enter";
    case VK_ESCAPE: return L"Esc";
    case VK_TAB: return L"Tab";
    case VK_BACK: return L"Bksp";
    case VK_CAPITAL: return L"Caps";
    case VK_UP: return L"↑";
    case VK_DOWN: return L"↓";
    case VK_LEFT: return L"←";
    case VK_RIGHT: return L"→";
    }
    if ((id >= 'A' && id <= 'Z') || (id >= '0' && id <= '9')) return std::wstring(1, static_cast<wchar_t>(id));
    if (id >= VK_F1 && id <= VK_F24) return L"F" + std::to_wstring(id - VK_F1 + 1);

    // Anything else: ask Windows for the key's name on the current keyboard layout.
    wchar_t name[32]{};
    const LONG scan{static_cast<LONG>(MapVirtualKeyW(static_cast<UINT>(id), MAPVK_VK_TO_VSC))};
    if (scan && GetKeyNameTextW(scan << 16, name, 32) > 0) return name;
    return L"#" + std::to_wstring(id);
}

Input::~Input() {
    if (hook_) UnhookWindowsHookEx(hook_);
}

bool Input::registerSink(HWND sink) {
    sink_ = sink;
    hook_ = SetWindowsHookExW(WH_KEYBOARD_LL, KeyboardProc, GetModuleHandleW(nullptr), 0);
    const RAWINPUTDEVICE mouse{0x01, 0x02, RIDEV_INPUTSINK, sink};
    return hook_ && RegisterRawInputDevices(&mouse, 1, sizeof(RAWINPUTDEVICE)) != FALSE;
}

// Runs for every key on the system: only post and return, Windows drops slow hooks.
LRESULT CALLBACK Input::KeyboardProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION) {
        const auto* key{reinterpret_cast<const KBDLLHOOKSTRUCT*>(lp)};
        const bool released{wp == WM_KEYUP || wp == WM_SYSKEYUP};
        PostMessageW(sink_, KeyMessage, key->vkCode, released ? 1 : 0);
    }
    return CallNextHookEx(nullptr, code, wp, lp); // never swallow the key
}

bool Input::handleKey(WPARAM vk, LPARAM released) {
    if (vk == 0 || vk >= 255 || vk == VK_PACKET) return false; // not real keys
    const int id{static_cast<int>(vk)};                       // already left/right specific
    return released ? release(id) : press(id);
}

bool Input::isDown(int id) const {
    return std::find(held_.begin(), held_.end(), id) != held_.end();
}

bool Input::press(int id) {
    if (isDown(id)) return false; // key auto-repeat
    held_.push_back(id);
    return true;
}

bool Input::release(int id) {
    const auto it{std::find(held_.begin(), held_.end(), id)};
    if (it == held_.end()) return false;
    held_.erase(it);
    return true;
}

bool Input::handleMouse(LPARAM rawInput) {
    RAWINPUT ri{};
    UINT size{sizeof(ri)};
    if (GetRawInputData(reinterpret_cast<HRAWINPUT>(rawInput), RID_INPUT, &ri, &size,
                        sizeof(RAWINPUTHEADER)) == static_cast<UINT>(-1))
        return false;

    if (ri.header.dwType == RIM_TYPEMOUSE) {
        const USHORT flags{ri.data.mouse.usButtonFlags};
        struct Button { USHORT down; USHORT up; int id; };
        static constexpr Button buttons[]{
            {RI_MOUSE_LEFT_BUTTON_DOWN, RI_MOUSE_LEFT_BUTTON_UP, MouseLeft},
            {RI_MOUSE_RIGHT_BUTTON_DOWN, RI_MOUSE_RIGHT_BUTTON_UP, MouseRight},
            {RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_UP, MouseMiddle},
            {RI_MOUSE_BUTTON_4_DOWN, RI_MOUSE_BUTTON_4_UP, MouseX1},
            {RI_MOUSE_BUTTON_5_DOWN, RI_MOUSE_BUTTON_5_UP, MouseX2},
        };
        bool changed{false};
        for (const Button& b : buttons) {
            if (flags & b.down) changed = press(b.id) || changed;
            if (flags & b.up) changed = release(b.id) || changed;
        }
        if (flags & RI_MOUSE_WHEEL) {
            const auto delta{static_cast<SHORT>(ri.data.mouse.usButtonData)};
            if (delta != 0) {
                const bool up{delta > 0};
                wheelUntil_[up ? 0 : 1] = GetTickCount64() + WheelFlashMs;
                changed = press(up ? WheelUp : WheelDown) || changed;
            }
        }
        return changed;
    }
    return false;
}

bool Input::expireWheel() {
    const ULONGLONG now{GetTickCount64()};
    bool changed{false};
    if (now >= wheelUntil_[0]) changed = release(WheelUp) || changed;
    if (now >= wheelUntil_[1]) changed = release(WheelDown) || changed;
    return changed;
}

bool Input::dropReleased() {
    const auto released{[](int id) {
        int vk{id};
        switch (id) {
        case MouseLeft: vk = VK_LBUTTON; break;
        case MouseRight: vk = VK_RBUTTON; break;
        case MouseMiddle: vk = VK_MBUTTON; break;
        case MouseX1: vk = VK_XBUTTON1; break;
        case MouseX2: vk = VK_XBUTTON2; break;
        case WheelUp: case WheelDown: return false; // handled by expireWheel
        }
        return (GetAsyncKeyState(vk) & 0x8000) == 0;
    }};
    return std::erase_if(held_, released) > 0;
}
