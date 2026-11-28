#pragma once
#include <windows.h>
#include <array>
#include <string>
#include <vector>

// Input ids: 0..255 are virtual-key codes, then mouse buttons and wheel directions.
enum InputId : int {
    MouseLeft = 256,
    MouseRight,
    MouseMiddle,
    MouseX1,
    MouseX2,
    WheelUp,
    WheelDown,
};

// Short display name: "W", "Shift", "LMB", "MWD", ...
std::wstring InputName(int id);

// Global keyboard/mouse state while unfocused.
// Keyboard: low-level hook, so it also sees keys other apps grab (e.g. GeForce Alt+F9).
// Mouse: Raw Input.
class Input {
public:
    static constexpr UINT KeyMessage{WM_APP + 2}; // posted to the sink: wParam = vk, lParam = 1 if released

    Input() = default;
    Input(const Input&) = delete;
    Input& operator=(const Input&) = delete;
    ~Input();

    bool registerSink(HWND sink);

    bool handleKey(WPARAM vk, LPARAM released); // true when the set of held inputs changed
    bool handleMouse(LPARAM rawInput);          // true when the set of held inputs changed
    bool expireWheel();                         // releases wheel "presses" whose flash time is over
    bool dropReleased();                        // clears keys whose release we missed (e.g. lock screen)

    bool isDown(int id) const;
    bool wheelActive() const { return isDown(WheelUp) || isDown(WheelDown); }
    const std::vector<int>& held() const { return held_; } // in press order

private:
    static constexpr ULONGLONG WheelFlashMs{150};
    static LRESULT CALLBACK KeyboardProc(int code, WPARAM wp, LPARAM lp);
    static inline HWND sink_{nullptr}; // the hook callback has no user data, so it posts here

    bool press(int id);
    bool release(int id);

    HHOOK hook_{nullptr};
    std::vector<int> held_{};
    std::array<ULONGLONG, 2> wheelUntil_{}; // [0] = up, [1] = down
};
