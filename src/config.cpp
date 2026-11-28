#include "config.hpp"

#include <windows.h>
#include <algorithm>
#include <filesystem>

namespace fs = std::filesystem;

namespace {

constexpr wchar_t Section[]{L"overlay"};

int readInt(const std::wstring& path, const wchar_t* key, int fallback) {
    constexpr DWORD BufSize{32};
    wchar_t buf[BufSize]{};
    GetPrivateProfileStringW(Section, key, L"", buf, BufSize, path.c_str());
    wchar_t* end{nullptr};
    const long value{wcstol(buf, &end, 10)};
    return end == buf ? fallback : static_cast<int>(value);
}

void write(const std::wstring& path, const wchar_t* key, const std::wstring& value) {
    WritePrivateProfileStringW(Section, key, value.c_str(), path.c_str());
}

} // namespace

std::wstring Config::defaultPath() {
    wchar_t appData[MAX_PATH]{};
    GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH);
    const fs::path dir{fs::path{appData} / L"InputOverlay"};
    std::error_code error{};
    fs::create_directories(dir, error);
    return (dir / L"config.ini").wstring();
}

void Config::load(const std::wstring& path) {
    const Config defaults{};
    x = readInt(path, L"x", defaults.x);
    y = readInt(path, L"y", defaults.y);
    opacity = std::clamp(readInt(path, L"opacity", defaults.opacity), 0, 255);

    constexpr DWORD BufSize{16};
    wchar_t buf[BufSize]{};
    GetPrivateProfileStringW(Section, L"mode", L"keyboard", buf, BufSize, path.c_str());
    mode = _wcsicmp(buf, L"keys") == 0 ? Mode::Keys : Mode::Keyboard;
}

void Config::save(const std::wstring& path) const {
    write(path, L"x", std::to_wstring(x));
    write(path, L"y", std::to_wstring(y));
    write(path, L"opacity", std::to_wstring(opacity));
    write(path, L"mode", mode == Mode::Keys ? L"keys" : L"keyboard");
}
