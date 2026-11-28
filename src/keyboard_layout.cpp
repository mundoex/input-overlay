#include "keyboard_layout.hpp"

#include "input.hpp"

#include <windows.h>
#include <initializer_list>
#include <utility>

namespace {

constexpr float Unit{24.f}; // one key unit, incl. gap
constexpr float Gap{3.f};

struct Key {
    int id{0};
    float width{1}; // in key units
    const wchar_t* label{nullptr}; // nullptr -> InputName(id)
};

class LayoutBuilder {
public:
    // Places keys left to right starting at (x, y), both in key units.
    void row(float y, float x, std::initializer_list<Key> keys) {
        for (const Key& k : keys) {
            add(k, x, y, 1);
            x += k.width;
        }
    }

    void add(const Key& k, float x, float y, float height) {
        caps_.push_back({k.id, k.label ? std::wstring{k.label} : InputName(k.id), x * Unit, y * Unit,
                         k.width * Unit - Gap, height * Unit - Gap});
    }

    void raw(KeyCap cap) { caps_.push_back(std::move(cap)); }

    std::vector<KeyCap> take() { return std::move(caps_); }

private:
    std::vector<KeyCap> caps_{};
};

} // namespace

std::vector<KeyCap> FullKeyboardLayout() {
    LayoutBuilder b{};

    // Function row
    b.row(0, 0, {{VK_ESCAPE}});
    b.row(0, 2, {{VK_F1}, {VK_F2}, {VK_F3}, {VK_F4}});
    b.row(0, 6.5f, {{VK_F5}, {VK_F6}, {VK_F7}, {VK_F8}});
    b.row(0, 11, {{VK_F9}, {VK_F10}, {VK_F11}, {VK_F12}});
    b.row(0, 15.25f, {{VK_SNAPSHOT, 1, L"Prt"}, {VK_SCROLL, 1, L"Scr"}, {VK_PAUSE, 1, L"Pse"}});

    // Main block
    constexpr float y{1.5f};
    b.row(y, 0, {{VK_OEM_3, 1, L"`"}, {'1'}, {'2'}, {'3'}, {'4'}, {'5'}, {'6'}, {'7'}, {'8'}, {'9'}, {'0'},
                 {VK_OEM_MINUS, 1, L"-"}, {VK_OEM_PLUS, 1, L"="}, {VK_BACK, 2}});
    b.row(y + 1, 0, {{VK_TAB, 1.5f}, {'Q'}, {'W'}, {'E'}, {'R'}, {'T'}, {'Y'}, {'U'}, {'I'}, {'O'}, {'P'},
                     {VK_OEM_4, 1, L"["}, {VK_OEM_6, 1, L"]"}, {VK_OEM_5, 1.5f, L"\\"}});
    b.row(y + 2, 0, {{VK_CAPITAL, 1.75f}, {'A'}, {'S'}, {'D'}, {'F'}, {'G'}, {'H'}, {'J'}, {'K'}, {'L'},
                     {VK_OEM_1, 1, L";"}, {VK_OEM_7, 1, L"'"}, {VK_RETURN, 2.25f}});
    b.row(y + 3, 0, {{VK_LSHIFT, 2.25f}, {'Z'}, {'X'}, {'C'}, {'V'}, {'B'}, {'N'}, {'M'},
                     {VK_OEM_COMMA, 1, L","}, {VK_OEM_PERIOD, 1, L"."}, {VK_OEM_2, 1, L"/"}, {VK_RSHIFT, 2.75f}});
    b.row(y + 4, 0, {{VK_LCONTROL, 1.25f}, {VK_LWIN, 1.25f}, {VK_LMENU, 1.25f}, {VK_SPACE, 6.25f},
                     {VK_RMENU, 1.25f}, {VK_RWIN, 1.25f}, {VK_APPS, 1.25f, L"Menu"}, {VK_RCONTROL, 1.25f}});

    // Navigation + arrows
    constexpr float nav{15.25f};
    b.row(y, nav, {{VK_INSERT, 1, L"Ins"}, {VK_HOME, 1, L"Hm"}, {VK_PRIOR, 1, L"PU"}});
    b.row(y + 1, nav, {{VK_DELETE, 1, L"Del"}, {VK_END, 1, L"End"}, {VK_NEXT, 1, L"PD"}});
    b.row(y + 3, nav + 1, {{VK_UP}});
    b.row(y + 4, nav, {{VK_LEFT}, {VK_DOWN}, {VK_RIGHT}});

    // Numpad
    constexpr float pad{18.75f};
    b.row(y, pad, {{VK_NUMLOCK, 1, L"Num"}, {VK_DIVIDE, 1, L"/"}, {VK_MULTIPLY, 1, L"*"}, {VK_SUBTRACT, 1, L"-"}});
    b.row(y + 1, pad, {{VK_NUMPAD7, 1, L"7"}, {VK_NUMPAD8, 1, L"8"}, {VK_NUMPAD9, 1, L"9"}});
    b.row(y + 2, pad, {{VK_NUMPAD4, 1, L"4"}, {VK_NUMPAD5, 1, L"5"}, {VK_NUMPAD6, 1, L"6"}});
    b.row(y + 3, pad, {{VK_NUMPAD1, 1, L"1"}, {VK_NUMPAD2, 1, L"2"}, {VK_NUMPAD3, 1, L"3"}});
    b.row(y + 4, pad, {{VK_NUMPAD0, 2, L"0"}, {VK_DECIMAL, 1, L"."}});
    b.add({VK_ADD, 1, L"+"}, pad + 3, y + 1, 2);
    b.add({VK_RETURN, 1, L"Ent"}, pad + 3, y + 3, 2);

    // Mouse, right of the numpad
    const float mx{(pad + 4.5f) * Unit};
    const float my{y * Unit};
    b.raw({MouseLeft, L"L", mx, my, 27, 46, 8});
    b.raw({WheelUp, L"▲", mx + 29, my, 13, 14, 3});
    b.raw({MouseMiddle, L"M", mx + 29, my + 16, 13, 14, 3});
    b.raw({WheelDown, L"▼", mx + 29, my + 32, 13, 14, 3});
    b.raw({MouseRight, L"R", mx + 44, my, 27, 46, 8});
    b.raw({-1, L"", mx, my + 49, 71, 67, 14});
    b.raw({MouseX2, L"M5", mx + 5, my + 57, 21, 19, 4});
    b.raw({MouseX1, L"M4", mx + 5, my + 80, 21, 19, 4});

    return b.take();
}
