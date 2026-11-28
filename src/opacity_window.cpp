#include "opacity_window.hpp"

#include <commctrl.h>
#include <string>

namespace {

constexpr int Width{300};
constexpr int Height{44};

int scaled(int px) { return MulDiv(px, static_cast<int>(GetDpiForSystem()), 96); }

} // namespace

OpacityWindow::~OpacityWindow() {
    if (hwnd_) DestroyWindow(hwnd_);
}

bool OpacityWindow::create(HINSTANCE instance) {
    const INITCOMMONCONTROLSEX controls{sizeof(INITCOMMONCONTROLSEX), ICC_BAR_CLASSES};
    InitCommonControlsEx(&controls);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    wc.lpszClassName = L"InputOverlayOpacity";
    RegisterClassExW(&wc);

    RECT frame{0, 0, scaled(Width), scaled(Height)};
    AdjustWindowRectEx(&frame, WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_TOOLWINDOW);
    hwnd_ = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, wc.lpszClassName, L"Opacity", WS_CAPTION | WS_SYSMENU,
                            0, 0, frame.right - frame.left, frame.bottom - frame.top, nullptr, nullptr, instance,
                            this);
    if (!hwnd_) return false;

    slider_ = CreateWindowExW(0, TRACKBAR_CLASSW, L"", WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS, scaled(8),
                              scaled(8), scaled(240), scaled(28), hwnd_, nullptr, instance, nullptr);
    label_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_CENTER, scaled(252), scaled(14), scaled(40),
                             scaled(20), hwnd_, nullptr, instance, nullptr);
    SendMessageW(label_, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
    SendMessageW(slider_, TBM_SETRANGE, TRUE, MAKELPARAM(0, 255));
    SendMessageW(slider_, TBM_SETPAGESIZE, 0, 16);
    return slider_ && label_;
}

void OpacityWindow::show(int opacity) {
    SendMessageW(slider_, TBM_SETPOS, TRUE, opacity);
    setLabel(opacity);

    // Open just above-left of the cursor (the tray is usually bottom-right).
    POINT cursor{};
    GetCursorPos(&cursor);
    RECT rect{};
    GetWindowRect(hwnd_, &rect);
    shown_ = true;
    SetWindowPos(hwnd_, HWND_TOPMOST, cursor.x - (rect.right - rect.left), cursor.y - (rect.bottom - rect.top), 0, 0,
                 SWP_NOSIZE | SWP_SHOWWINDOW);
    SetForegroundWindow(hwnd_);
    SetFocus(slider_); // arrow keys / PgUp / PgDn work too
}

void OpacityWindow::setLabel(int opacity) {
    SetWindowTextW(label_, std::to_wstring(opacity).c_str());
}

void OpacityWindow::hide() {
    if (!shown_) return; // hiding re-sends WM_ACTIVATE; only report once
    shown_ = false;
    ShowWindow(hwnd_, SW_HIDE);
    if (onClosed) onClosed();
}

LRESULT CALLBACK OpacityWindow::WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        const auto* cs{reinterpret_cast<CREATESTRUCTW*>(lp)};
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* self{reinterpret_cast<OpacityWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA))};
    if (self) {
        switch (msg) {
        case WM_HSCROLL: {
            const int opacity{static_cast<int>(SendMessageW(self->slider_, TBM_GETPOS, 0, 0))};
            self->setLabel(opacity);
            if (self->onChanged) self->onChanged(opacity);
            return 0;
        }
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE) self->hide(); // click elsewhere closes it
            return 0;
        case WM_CLOSE:
            self->hide();
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
