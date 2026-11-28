#include "app.hpp"

#include <windows.h>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    const HANDLE mutex{CreateMutexW(nullptr, TRUE, L"Local\\InputOverlaySingleInstance")};
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        MessageBoxW(nullptr, L"Input Overlay is already running (see the tray).", L"Input Overlay",
                    MB_ICONINFORMATION);
        return 0;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    App app{instance};
    const int result{app.run()};
    if (mutex) CloseHandle(mutex);
    return result;
}
