#pragma once
#include "config.hpp"
#include "input.hpp"
#include "keyboard_layout.hpp"

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <functional>
#include <string>
#include <vector>

// Topmost, click-through, never-focused window drawn with Direct2D into a
// per-pixel-alpha layered window.
class Overlay {
public:
    Overlay() = default;
    Overlay(const Overlay&) = delete;
    Overlay& operator=(const Overlay&) = delete;
    ~Overlay();

    bool create(HINSTANCE instance);
    void render(const Input& input, Mode mode);

    void moveTo(POINT position);
    POINT position() const;
    void setVisible(bool visible);
    void setEditMode(bool editing); // editing: draggable + highlighted
    void setOpacity(int opacity) { opacity_ = static_cast<BYTE>(opacity); }

    std::function<void(POINT)> onMoved{}; // called after the user drags it in edit mode

private:
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    void renderKeyboard(const Input& input, float scale);
    void renderKeys(const Input& input, float scale);
    // content = size without the edit-mode hint line (added below it while editing)
    bool beginFrame(SIZE content, float fontSize, float scale);
    void drawCap(D2D1_RECT_F rect, float radius, const std::wstring& label, bool pressed);
    void endFrame();

    bool ensureSurface(SIZE size);
    bool ensureTarget();
    bool ensureFormat(Microsoft::WRL::ComPtr<IDWriteTextFormat>& format, float& cachedSize, float fontSize);
    float textWidth(const std::wstring& text, IDWriteTextFormat* format);

    HWND hwnd_{nullptr};
    HDC memDC_{nullptr};
    HBITMAP dib_{nullptr};
    HBITMAP oldBitmap_{nullptr};
    SIZE size_{0, 0};

    Microsoft::WRL::ComPtr<ID2D1Factory> d2d_{};
    Microsoft::WRL::ComPtr<IDWriteFactory> dwrite_{};
    Microsoft::WRL::ComPtr<ID2D1DCRenderTarget> target_{};
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_{};
    Microsoft::WRL::ComPtr<IDWriteTextFormat> format_{};
    float formatSize_{0};
    Microsoft::WRL::ComPtr<IDWriteTextFormat> hintFormat_{};
    float hintFormatSize_{0};

    std::vector<KeyCap> caps_{FullKeyboardLayout()};
    float layoutWidth_{0};
    float layoutHeight_{0};

    bool editing_{false};
    BYTE opacity_{150};
};
