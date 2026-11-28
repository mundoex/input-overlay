#pragma once
#include <string>

enum class Mode { Keyboard, Keys };

// Persisted settings: overlay position (screen px), opacity and mode.
struct Config {
    int x{20};
    int y{20};
    int opacity{150}; // 0..255
    Mode mode{Mode::Keyboard};

    // %APPDATA%\InputOverlay\config.ini (folder is created if missing).
    static std::wstring defaultPath();

    void load(const std::wstring& path);
    void save(const std::wstring& path) const;
};
