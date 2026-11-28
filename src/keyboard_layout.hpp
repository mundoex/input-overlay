#pragma once
#include <string>
#include <vector>

// One drawn rectangle of the keyboard-mode overlay, in px at 96 DPI.
struct KeyCap {
    int id{-1}; // InputId / virtual key; -1 = decoration only
    std::wstring label{};
    float x{0};
    float y{0};
    float w{0};
    float h{0};
    float radius{4};
};

// Full 104-key keyboard plus a mouse.
std::vector<KeyCap> FullKeyboardLayout();
