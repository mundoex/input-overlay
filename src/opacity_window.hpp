#pragma once
#include <windows.h>

#include <functional>

// Small popup with a 0..255 slider. Hides itself when it loses focus.
class OpacityWindow {
public:
    OpacityWindow() = default;
    OpacityWindow(const OpacityWindow&) = delete;
    OpacityWindow& operator=(const OpacityWindow&) = delete;
    ~OpacityWindow();

    bool create(HINSTANCE instance);
    void show(int opacity); // opens next to the mouse cursor

    std::function<void(int)> onChanged{}; // called live while dragging
    std::function<void()> onClosed{};     // called once when the popup hides

private:
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void setLabel(int opacity);
    void hide();

    bool shown_{false};
    HWND hwnd_{nullptr};
    HWND slider_{nullptr};
    HWND label_{nullptr};
};
