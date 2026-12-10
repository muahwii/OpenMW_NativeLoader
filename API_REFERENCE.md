# OpenMW_NativeLoader API Reference (v1.18.0)

Build native Windows x64 C++20 plugins and two-way OpenMW-Lua integrations without modifying or recompiling `openmw.exe`.

## 1. OpenMW-Lua Interface (`I.OpenMWNative`)

Enable `OpenMW_NativeBridge` in Mod Organizer 2, then import `openmw.interfaces`. Always guard calls with `if I.OpenMWNative then` so your mod degrades gracefully if `version.dll` is not installed:

```lua
local I = require("openmw.interfaces")

return {
    engineHandlers = {
        onKeyPress = function(key)
            if key.symbol == "h" and I.OpenMWNative and I.OpenMWNative.isLoaded() then
                I.OpenMWNative.setOverlayBanner("HELLO FROM OPENMW-LUA!", 2000)
                I.OpenMWNative.rumble(0.4, 0.4, 120)
            end
        end
    }
}
```

### Telemetry, Overlay HUD & Hardware APIs
- `I.OpenMWNative.version` / `I.OpenMWNative.isLoaded()` / `I.OpenMWNative.getExeBase()` / `I.OpenMWNative.getQpcMicros()`
- `I.OpenMWNative.getMouseVelocity()` -> `{ dx, dy, peakSpeed }` (`px/s`)
- `I.OpenMWNative.getWindowMetrics()` -> `{ width, height, focused }` / `I.OpenMWNative.getSystemStats()` -> `{ ramMB, reloadCount }`
- `I.OpenMWNative.toggleOverlay()` / `I.OpenMWNative.setOverlayBanner(text, ms)` / `I.OpenMWNative.setOverlayConfig(x, y, hexRgb)`
- `I.OpenMWNative.beep(hz, ms)` / `I.OpenMWNative.playSoundFile(path, vol)` / `I.OpenMWNative.rumble(l, r, ms)` / `I.OpenMWNative.flashWindow()`
- `I.OpenMWNative.isKeyDown(keyName)` / `I.OpenMWNative.getClipboard()` / `I.OpenMWNative.setClipboard(text)`
- `I.OpenMWNative.requestListFiles(dir)` / `I.OpenMWNative.requestReadFile(path)` / `I.OpenMWNative.writeTextFile(path, text)` / `I.OpenMWNative.getIoResult()`
- `I.OpenMWNative.reloadBridge()` / `I.OpenMWNative.reloadPlugins()`

### Overlay HUD Configuration (`OpenMW_Plugins\overlay_config.ini`)
Created automatically next to `OpenMW_Overlay.dll` and persisted whenever you toggle HUD settings. Virtual-key codes use standard Win32 hex values (`0x01`–`0xFE`):

```ini
visible=1
theme=0
corner=0
mini=0
keyToggle=0x76
keyTheme=0x77
keyCorner=0x78
keyMini=0x79
```

- `keyToggle` (default `0x76` / `F7`): Show/hide the HUD overlay.
- `keyTheme` (default `0x77` / `F8`): Cycle through 5 accent color themes (`0`–`4`).
- `keyCorner` (default `0x78` / `F9`): Snap HUD across 4 screen corners (`0`–`3`).
- `keyMini` (default `0x79` / `F10`): Toggle compact Mini-HUD mode (`0` = full sparkline + flick bar, `1` = compact FPS/RAM bar).

## 2. Writing a Native C++20 Plugin (`sdk/openmw_native_api.h`)

Release archives include `sdk\openmw_native_api.h` (sourced from `src\openmw_native_api.h`). Drop any compiled DLL exporting `OpenMWPlugin_Init` and `OpenMWPlugin_Shutdown` into `OpenMW_Plugins\`. Plugins are shadow-copied on load and hot-reload live when recompiled.

```cpp
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api;
    g_api->Log("[MyPlugin] Loaded at base=0x%llX", (unsigned long long)api->exeBase);
    return true;
}

extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    if (g_api) g_api->Log("[MyPlugin] Unloaded.");
}
```

Compile with MinGW-w64:
```powershell
x86_64-w64-mingw32-g++ -O2 -shared -std=c++20 MyPlugin.cpp -Isdk -o OpenMW_Plugins\MyPlugin.dll -static-libgcc -static-libstdc++
```

## 3. Building, Packaging & Verifying Checksums (`build.ps1`)

Build from source using PowerShell and MinGW-w64 (`-std=c++20 -Wall -Wextra -Werror`):

```powershell
.\build.ps1 -Clean -Package -Deploy
```

- `-Clean`: Removes `dist\` before compiling.
- `-Package`: Compiles PE version resources (`windres.exe`), builds all DLLs, generates `dist\SHA256SUMS.txt`, and bundles `dist\OpenMW_NativeLoader-win64.zip` (containing `version.dll`, `OpenMW_Plugins\`, `lua_mod\`, `sdk\openmw_native_api.h`, `examples\`, and `SHA256SUMS.txt`).
- `-Deploy`: Copies built binaries to both `C:\OpenMW 0.51.0` and the MO2 mod mirror folder.
- `-BumpVersion <X.Y.Z>`: Updates `src\version_info.rc`, `src\OpenMW_Overlay.cpp`, and `README.md` to `vX.Y.Z` before building.

### Verifying Release Integrity (`SHA256SUMS.txt`)
Every build and GitHub release includes `SHA256SUMS.txt`. Verify extracted DLLs in PowerShell:

```powershell
Get-FileHash .\version.dll, .\OpenMW_Plugins\OpenMW_LuaBridge.dll, .\OpenMW_Plugins\OpenMW_Overlay.dll -Algorithm SHA256
Get-Content .\SHA256SUMS.txt
```