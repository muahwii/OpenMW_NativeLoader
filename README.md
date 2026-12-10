# OpenMW_NativeLoader (v1.1.0-wip)

SKSE-style C++ native plugin loader (`version.dll` proxy) and two-way OpenMW-Lua <-> C++ bridge for **OpenMW (Windows x64)**.

## Features
- **Zero-Patch Proxy Loader (`version.dll`):** Loads plugins from `OpenMW_Plugins\` with automatic shadow-copy hot-reloading.
- **Native Plugin SDK (`openmw_native_api.h` v2):** Exposes `exeBase`, `exeSize`, shared logging, wildcard `FindPattern`, and x64 `HookFunction` / `UnhookFunction` detours.
- **Two-Way Lua Bridge (`I.OpenMWNative`):**
  - **Telemetry & Input:** `getQpcMicros()`, `getMouseVelocity()` (`dx`, `dy`, `peakSpeed`), `isLoaded()`, `getExeBase()`, `getState()`.
  - **System & Feedback:** `getClipboard()`, `setClipboard(text)`, `beep(freq, ms)`, `flashWindow()`, `rumble(left, right, ms)`.
  - **Memory & Hot-Reload:** `requestReadBytes(rva, len)`, `requestScan(pattern)`, `reloadBridge()`, `reloadPlugins()`.

## Build & Install
1. Run `.\build.ps1` (requires MinGW-w64 `x86_64-w64-mingw32-g++` on `PATH`).
2. Copy `dist\version.dll` next to `openmw.exe` and `dist\OpenMW_LuaBridge.dll` into `OpenMW_Plugins\`.
3. Enable `lua_mod\OpenMW_NativeBridge` near the top of your Mod Organizer 2 load order.

Created by **muahwii**.