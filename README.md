# OpenMW_NativeLoader (v1.10.1)

C++ native plugin loader (`version.dll` proxy), two-way OpenMW-Lua bridge, and live transparent overlay HUD for **OpenMW (Windows x64)**.

## Features

- **Proxy Loader (`version.dll`):** Auto-loads plugins from `OpenMW_Plugins\` with shadow-copy hot-reloading.
- **Native Plugin SDK (`openmw_native_api.h` v2):** Exposes `exeBase`, `exeSize`, shared logging, wildcard `FindPattern`, and x64 detours.
- **Two-Way Lua Bridge (`I.OpenMWNative`):** Exposes QPC timers, mouse flick velocity, clipboard, beep, window flash, XInput rumble, memory reads, and overlay controls.
- **Transparent Overlay HUD (`OpenMW_Overlay.dll`):** Anchors to OpenMW's window with `F7` toggle, live DWM FPS/frame-time readout, kinetic flick velocity bar, and Lua banners.

## Build & Install

1. Run `.\build.ps1` (requires MinGW-w64 `x86_64-w64-mingw32-g++`).
2. Copy `dist\version.dll` next to `openmw.exe` and `dist\OpenMW_LuaBridge.dll` + `dist\OpenMW_Overlay.dll` into `OpenMW_Plugins\`.
3. Enable `lua_mod\OpenMW_NativeBridge` in Mod Organizer 2.

Created by **muahwii**.