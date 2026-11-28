cmake_minimum_required(VERSION 3.20)
project(input_overlay CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Debug (dev):  /Od /Zi /RTC1 - no optimizations, debug info, runtime checks.
# Release:      /O2 /DNDEBUG plus link-time optimization across all files.
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

add_executable(input-overlay WIN32
    src/main.cpp
    src/app.cpp
    src/config.cpp
    src/input.cpp
    src/keyboard_layout.cpp
    src/opacity_window.cpp
    src/overlay.cpp
    res/app.rc
)

target_compile_definitions(input-overlay PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(input-overlay PRIVATE d2d1 dwrite comctl32)

if(MSVC)
    # Modern (themed) look for the slider.
    target_link_options(input-overlay PRIVATE
        "/MANIFESTDEPENDENCY:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'")
endif()

if(MSVC)
    target_compile_options(input-overlay PRIVATE /W4 /permissive- /utf-8)
    # Static CRT: runs on any Windows 10/11 machine without redistributables.
    set_property(TARGET input-overlay PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    target_compile_options(input-overlay PRIVATE -Wall -Wextra)
    target_link_options(input-overlay PRIVATE -municode -static)
endif()
