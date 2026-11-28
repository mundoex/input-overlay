#include "overlay.hpp"

#include <cmath>
#include <iterator>

using Microsoft::WRL::ComPtr;

namespace {

constexpr float Pad{2.f};
constexpr float KeyFontSize{9.f};
constexpr float LineFontSize{16.f};
constexpr float LineHeight{30.f};
constexpr float LinePadding{12.f};
constexpr float HintFontSize{11.f};
constexpr float HintHeight{20.f};
constexpr wchar_t EditHint[]{L"Drag to move  ·  Esc to finish"};

constexpr D2D1_COLOR_F IdleFill{0.12f, 0.12f, 0.12f, 0.80f};
constexpr D2D1_COLOR_F IdleText{0.82f, 0.82f, 0.82f, 1.f};
constexpr D2D1_COLOR_F PressedFill{0.94f, 0.94f, 0.94f, 1.f};
constexpr D2D1_COLOR_F PressedText{0.07f, 0.07f, 0.07f, 1.f};
constexpr D2D1_COLOR_F Border{1.f, 1.f, 1.f, 0.25f};
constexpr D2D1_COLOR_F EditFill{1.f, 0.75f, 0.f, 0.18f};
constexpr D2D1_COLOR_F EditBorder{1.f, 0.75f, 0.f, 0.95f};

LONG ceilPx(float v) {
    const LONG px{static_cast<LONG>(std::ceil(v))};
    return px < 1 ? 1 : px;
}

} // namespace

Overlay::~Overlay() {
    if (dib_) {
        SelectObject(memDC_, oldBitmap_);
        DeleteObject(dib_);
    }
    if (memDC_) DeleteDC(memDC_);
    if (hwnd_) DestroyWindow(hwnd_);
}

bool Overlay::create(HINSTANCE instance) {
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d_.GetAddressOf()))) return false;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(dwrite_.GetAddressOf()))))
        return false;

    for (const KeyCap& cap : caps_) {
        if (cap.x + cap.w > layoutWidth_) layoutWidth_ = cap.x + cap.w;
        if (cap.y + cap.h > layoutHeight_) layoutHeight_ = cap.y + cap.h;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_SIZEALL);
    wc.lpszClassName = L"InputOverlayWindow";
    RegisterClassExW(&wc);

    hwnd_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                            wc.lpszClassName, L"Input Overlay", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, instance,
                            this);
    memDC_ = CreateCompatibleDC(nullptr);
    return hwnd_ && memDC_;
}

LRESULT CALLBACK Overlay::WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        const auto* cs{reinterpret_cast<CREATESTRUCTW*>(lp)};
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* self{reinterpret_cast<Overlay*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA))};
    if (self) {
        switch (msg) {
        case WM_NCHITTEST: return self->editing_ ? HTCAPTION : HTTRANSPARENT; // edit: drag anywhere
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_EXITSIZEMOVE:
            if (self->onMoved) self->onMoved(self->position());
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void Overlay::render(const Input& input, Mode mode) {
    const float scale{static_cast<float>(GetDpiForWindow(hwnd_)) / 96.f};
    if (mode == Mode::Keyboard) renderKeyboard(input, scale);
    else renderKeys(input, scale);
}

void Overlay::renderKeyboard(const Input& input, float s) {
    const SIZE content{ceilPx((layoutWidth_ + 2 * Pad) * s), ceilPx((layoutHeight_ + 2 * Pad) * s)};
    if (!beginFrame(content, KeyFontSize * s, s)) return;
    for (const KeyCap& cap : caps_) {
        const D2D1_RECT_F rect{(Pad + cap.x) * s, (Pad + cap.y) * s, (Pad + cap.x + cap.w) * s,
                               (Pad + cap.y + cap.h) * s};
        drawCap(rect, cap.radius * s, cap.label, cap.id >= 0 && input.isDown(cap.id));
    }
    endFrame();
}

void Overlay::renderKeys(const Input& input, float s) {
    std::wstring text{};
    for (int id : input.held()) {
        if (!text.empty()) text += L"  ";
        text += InputName(id);
    }
    if (text.empty() && editing_) text = L"Keys";
    if (!ensureFormat(format_, formatSize_, LineFontSize * s)) return;

    const float width{text.empty() ? 0 : textWidth(text, format_.Get()) + 2 * LinePadding * s};

    // Nothing held: shrink to an invisible 1x1 window.
    const SIZE content{text.empty() ? SIZE{1, 1}
                                    : SIZE{ceilPx(width + 2 * Pad * s), ceilPx((LineHeight + 2 * Pad) * s)}};
    if (!beginFrame(content, LineFontSize * s, s)) return;
    if (!text.empty()) {
        const D2D1_RECT_F rect{Pad * s, Pad * s, Pad * s + width, (Pad + LineHeight) * s};
        drawCap(rect, 8 * s, text, false);
    }
    endFrame();
}

bool Overlay::beginFrame(SIZE content, float fontSize, float s) {
    if (!ensureFormat(format_, formatSize_, fontSize)) return false;

    // Edit mode: extra line under the content for the hint, at least as wide as the hint.
    SIZE size{content};
    if (editing_) {
        if (!ensureFormat(hintFormat_, hintFormatSize_, HintFontSize * s)) return false;
        const LONG hintWidth{ceilPx(textWidth(EditHint, hintFormat_.Get()) + 2 * LinePadding * s)};
        if (hintWidth > size.cx) size.cx = hintWidth;
        size.cy += ceilPx(HintHeight * s);
    }

    if (!ensureSurface(size) || !ensureTarget()) return false;
    const RECT rc{0, 0, size_.cx, size_.cy};
    if (FAILED(target_->BindDC(memDC_, &rc))) return false;
    target_->BeginDraw();
    target_->Clear(D2D1::ColorF(0, 0, 0, 0));
    if (editing_) {
        const D2D1_RECT_F all{0, 0, static_cast<float>(size_.cx), static_cast<float>(size_.cy)};
        brush_->SetColor(EditFill);
        target_->FillRectangle(all, brush_.Get());
        brush_->SetColor(EditBorder);
        target_->DrawRectangle({1, 1, all.right - 1, all.bottom - 1}, brush_.Get(), 2.f);
        const D2D1_RECT_F hint{0, static_cast<float>(content.cy), all.right, all.bottom};
        target_->DrawTextW(EditHint, static_cast<UINT32>(std::size(EditHint) - 1), hintFormat_.Get(), hint,
                           brush_.Get());
    }
    return true;
}

float Overlay::textWidth(const std::wstring& text, IDWriteTextFormat* format) {
    ComPtr<IDWriteTextLayout> layout{};
    dwrite_->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), format, 10000.f, 1000.f, &layout);
    DWRITE_TEXT_METRICS metrics{};
    if (layout) layout->GetMetrics(&metrics);
    return metrics.widthIncludingTrailingWhitespace;
}

void Overlay::drawCap(D2D1_RECT_F rect, float radius, const std::wstring& label, bool pressed) {
    brush_->SetColor(pressed ? PressedFill : IdleFill);
    target_->FillRoundedRectangle({rect, radius, radius}, brush_.Get());
    brush_->SetColor(Border);
    const D2D1_RECT_F inner{rect.left + 0.5f, rect.top + 0.5f, rect.right - 0.5f, rect.bottom - 0.5f};
    target_->DrawRoundedRectangle({inner, radius, radius}, brush_.Get(), 1.f);
    if (!label.empty()) {
        brush_->SetColor(pressed ? PressedText : IdleText);
        target_->DrawTextW(label.c_str(), static_cast<UINT32>(label.size()), format_.Get(), rect, brush_.Get(),
                           D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
}

void Overlay::endFrame() {
    if (target_->EndDraw() == D2DERR_RECREATE_TARGET) { // device lost: rebuild on the next frame
        brush_.Reset();
        target_.Reset();
        return;
    }
    HDC screen{GetDC(nullptr)};
    POINT source{0, 0};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, opacity_, AC_SRC_ALPHA};
    UpdateLayeredWindow(hwnd_, screen, nullptr, &size_, memDC_, &source, 0, &blend, ULW_ALPHA);
    ReleaseDC(nullptr, screen);
}

bool Overlay::ensureSurface(SIZE size) {
    if (dib_ && size.cx == size_.cx && size.cy == size_.cy) return true;
    if (dib_) {
        SelectObject(memDC_, oldBitmap_);
        DeleteObject(dib_);
        dib_ = nullptr;
    }
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = size.cx;
    info.bmiHeader.biHeight = -size.cy; // top-down
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits{nullptr};
    dib_ = CreateDIBSection(memDC_, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dib_) return false;
    oldBitmap_ = static_cast<HBITMAP>(SelectObject(memDC_, dib_));
    size_ = size;
    return true;
}

bool Overlay::ensureTarget() {
    if (target_) return true;
    const auto props{D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED))};
    if (FAILED(d2d_->CreateDCRenderTarget(&props, &target_))) return false;
    target_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); // ClearType needs an opaque background
    return SUCCEEDED(target_->CreateSolidColorBrush(IdleFill, &brush_));
}

bool Overlay::ensureFormat(ComPtr<IDWriteTextFormat>& format, float& cachedSize, float fontSize) {
    if (format && cachedSize == fontSize) return true;
    format.Reset();
    if (FAILED(dwrite_->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
                                         DWRITE_FONT_STRETCH_NORMAL, fontSize, L"en-us", &format)))
        return false;
    format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    cachedSize = fontSize;
    return true;
}

void Overlay::moveTo(POINT position) {
    SetWindowPos(hwnd_, HWND_TOPMOST, position.x, position.y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
}

POINT Overlay::position() const {
    RECT rect{};
    GetWindowRect(hwnd_, &rect);
    return {rect.left, rect.top};
}

void Overlay::setVisible(bool visible) {
    if (visible) {
        // Re-asserting topmost also lifts it above windows that became topmost later.
        SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    } else {
        ShowWindow(hwnd_, SW_HIDE);
    }
}

void Overlay::setEditMode(bool editing) {
    editing_ = editing;
    LONG_PTR style{GetWindowLongPtrW(hwnd_, GWL_EXSTYLE)};
    style = editing ? (style & ~WS_EX_TRANSPARENT) : (style | WS_EX_TRANSPARENT);
    SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, style);
}
