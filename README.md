# Input Overlay

Always-on-top, click-through display of your keyboard and mouse input.
C++ / Win32 / Direct2D, no dependencies.

## Build

```
cmake --preset default            # once
cmake --build --preset dev        # no optimizations, debug info -> build/Debug/input-overlay.exe
cmake --build --preset release    # optimized                    -> build/Release/input-overlay.exe
```

Ship `build/Release/input-overlay.exe` - it's the only file needed.

## Modes

- **Keyboard** - small full keyboard + mouse; pressed keys light up.
- **Keys** - one line with what's held right now, in press order: `W`, `Ctrl  W`, `LMB`,
  `MWD` (wheel down), `MWU` (wheel up), `MMB`, `M4`/`M5`.

## Tray menu

- **Edit position** - drag the overlay, then press **Esc** (or untick) to lock it in place and save
- **Reset position** - back to the top-left corner (20, 20)
- **Set mode** - Keyboard / Keys
- **Set opacity...** - slider 0..255 (default 150), applies live; click elsewhere to close (saved on close)
- **Hide / Show**
- **Quit**

## config.ini

Stored in `%APPDATA%\InputOverlay\config.ini`, created automatically.

```
[overlay]
x=20
y=20
opacity=150
mode=keyboard
```

- `x`, `y` - screen position of the overlay's top-left corner
- `opacity` - 0..255
- `mode` - `keyboard` or `keys`

Don't put comments on the same line as a value.

## Notes

- Keys are read with a low-level keyboard hook, so keys that other apps grab as hotkeys
  (e.g. GeForce Alt+F9 / Alt+F10) still show. The keys are never blocked.
- Can't draw over exclusive-fullscreen games (borderless windowed works).
- While an app running as administrator is focused, no input is seen unless the overlay
  also runs as administrator.
