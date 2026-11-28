#include "app.hpp"
#include "resource.h"

#include <shellapi.h>

namespace {

constexpr UINT TrayMessage{WM_APP + 1};
constexpr UINT_PTR WheelTimer{1};     // ends the short mouse-wheel flash
constexpr UINT_PTR HousekeepingTimer{2}; // stuck-key cleanup + keep topmost

enum Command : UINT {
    CmdEdit = 1,
    CmdResetPosition,
    CmdModeKeyboard,
    CmdModeKeys,
    CmdOpacity,
    CmdToggleHidden,
    CmdQuit,
};

NOTIFYICONDATAW trayData(HWND hwnd) {
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = hwnd;
    data.uID = 1;
    return data;
}

} // namespace

int App::run() {
    config_.load(configPath_);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance_;
    wc.lpszClassName = L"InputOverlayMain";
    RegisterClassExW(&wc);
    // Never shown: receives raw input, tray and timer messages.
    hwnd_ = CreateWindowExW(0, wc.lpszClassName, L"Input Overlay", WS_OVERLAPPED, 0, 0, 0, 0, nullptr, nullptr,
                            instance_, this);
    if (!hwnd_ || !overlay_.create(instance_) || !opacityWindow_.create(instance_)) {
        MessageBoxW(nullptr, L"Failed to create the overlay.", L"Input Overlay", MB_ICONERROR);
        return 1;
    }

    overlay_.setOpacity(config_.opacity);
    // Live changes stay in memory; the file is written once the edit is finished.
    overlay_.onMoved = [this](POINT position) {
        config_.x = position.x;
        config_.y = position.y;
    };
    opacityWindow_.onChanged = [this](int opacity) { setOpacity(opacity); };
    opacityWindow_.onClosed = [this] { save(); };
    overlay_.moveTo({config_.x, config_.y});
    render();
    overlay_.setVisible(true);

    input_.registerSink(hwnd_);
    taskbarCreated_ = RegisterWindowMessageW(L"TaskbarCreated");
    addTrayIcon();
    SetTimer(hwnd_, HousekeepingTimer, 1000, nullptr);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

LRESULT CALLBACK App::WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        const auto* cs{reinterpret_cast<CREATESTRUCTW*>(lp)};
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* self{reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA))};
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);
    self->hwnd_ = hwnd; // needed before CreateWindowExW returns
    return self->handle(msg, wp, lp);
}

LRESULT App::handle(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case Input::KeyMessage:
        if (editing_ && wp == VK_ESCAPE && !lp) { // Esc finishes editing at the current position
            input_.handleKey(wp, lp);
            toggleEditing();
            return 0;
        }
        if (input_.handleKey(wp, lp)) render();
        return 0;

    case WM_INPUT:
        if (input_.handleMouse(lp)) {
            render();
            if (input_.wheelActive()) SetTimer(hwnd_, WheelTimer, 50, nullptr);
        }
        break; // DefWindowProc must still run for WM_INPUT

    case WM_TIMER:
        if (wp == WheelTimer) {
            if (input_.expireWheel()) render();
            if (!input_.wheelActive()) KillTimer(hwnd_, WheelTimer);
        } else if (wp == HousekeepingTimer) {
            if (input_.dropReleased()) render();
            if (!hidden_) overlay_.setVisible(true);
        }
        return 0;

    case TrayMessage:
        if (lp == WM_RBUTTONUP || lp == WM_LBUTTONUP) showMenu();
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case CmdOpacity: opacityWindow_.show(config_.opacity); break;
        case CmdEdit: toggleEditing(); break;
        case CmdResetPosition: resetPosition(); break;
        case CmdModeKeyboard: setMode(Mode::Keyboard); break;
        case CmdModeKeys: setMode(Mode::Keys); break;
        case CmdToggleHidden: toggleHidden(); break;
        case CmdQuit: DestroyWindow(hwnd_); break;
        }
        return 0;

    case WM_DESTROY:
        save(); // e.g. quit while still in edit mode
        removeTrayIcon();
        PostQuitMessage(0);
        return 0;
    }
    if (msg == taskbarCreated_ && msg != 0) { // Explorer restarted: tray icon is gone
        addTrayIcon();
        return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

void App::render() {
    if (!hidden_) overlay_.render(input_, config_.mode);
}

void App::showMenu() {
    HMENU modes{CreatePopupMenu()};
    AppendMenuW(modes, MF_STRING | (config_.mode == Mode::Keyboard ? MF_CHECKED : 0), CmdModeKeyboard, L"Keyboard");
    AppendMenuW(modes, MF_STRING | (config_.mode == Mode::Keys ? MF_CHECKED : 0), CmdModeKeys, L"Keys");

    HMENU menu{CreatePopupMenu()};
    AppendMenuW(menu, MF_STRING | (editing_ ? MF_CHECKED : 0), CmdEdit, L"Edit position (Esc to finish)");
    AppendMenuW(menu, MF_STRING, CmdResetPosition, L"Reset position");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(modes), L"Set mode");
    AppendMenuW(menu, MF_STRING, CmdOpacity, L"Set opacity...");
    AppendMenuW(menu, MF_STRING, CmdToggleHidden, hidden_ ? L"Show" : L"Hide");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, CmdQuit, L"Quit");

    POINT cursor{};
    GetCursorPos(&cursor);
    SetForegroundWindow(hwnd_); // so the menu closes when clicking elsewhere
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, cursor.x, cursor.y, 0, hwnd_, nullptr);
    PostMessageW(hwnd_, WM_NULL, 0, 0);
    DestroyMenu(menu); // also destroys the submenu
}

void App::save() const {
    config_.save(configPath_);
}

void App::setMode(Mode mode) {
    config_.mode = mode;
    save();
    render();
}

void App::setOpacity(int opacity) { // live while dragging; saved when the slider closes
    config_.opacity = opacity;
    overlay_.setOpacity(opacity);
    render();
}

void App::resetPosition() {
    const Config defaults{};
    config_.x = defaults.x;
    config_.y = defaults.y;
    overlay_.moveTo({config_.x, config_.y});
    save();
}

void App::toggleEditing() {
    editing_ = !editing_;
    if (editing_ && hidden_) toggleHidden();
    overlay_.setEditMode(editing_);
    if (!editing_) save(); // done dragging
    render();
}

void App::toggleHidden() {
    hidden_ = !hidden_;
    render();
    overlay_.setVisible(!hidden_);
}

void App::addTrayIcon() {
    NOTIFYICONDATAW data{trayData(hwnd_)};
    data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    data.uCallbackMessage = TrayMessage;
    // Small-icon size so the tray gets the crisp 16/20/24px image, not a shrunk 32px one.
    data.hIcon = static_cast<HICON>(LoadImageW(instance_, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
                                               GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
                                               LR_SHARED));
    wcscpy_s(data.szTip, L"Input Overlay");
    Shell_NotifyIconW(NIM_ADD, &data);
}

void App::removeTrayIcon() {
    NOTIFYICONDATAW data{trayData(hwnd_)};
    Shell_NotifyIconW(NIM_DELETE, &data);
}
