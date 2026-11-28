#pragma once
#include "config.hpp"
#include "input.hpp"
#include "opacity_window.hpp"
#include "overlay.hpp"

#include <windows.h>
#include <string>

// Owns the hidden message window (raw input, tray icon, timers) and the overlay.
class App {
public:
    explicit App(HINSTANCE instance) : instance_{instance} {}
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    int run();

private:
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp);

    void render();
    void save() const;
    void showMenu();
    void setMode(Mode mode);
    void setOpacity(int opacity);
    void resetPosition();
    void toggleEditing();
    void toggleHidden();
    void addTrayIcon();
    void removeTrayIcon();

    HINSTANCE instance_{nullptr};
    HWND hwnd_{nullptr};
    UINT taskbarCreated_{0};

    std::wstring configPath_{Config::defaultPath()};
    Config config_{};
    Input input_{};
    Overlay overlay_{};
    OpacityWindow opacityWindow_{};
    bool editing_{false};
    bool hidden_{false};
};
