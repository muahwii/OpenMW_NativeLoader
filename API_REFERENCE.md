# OpenMW_NativeLoader API Reference (v1.11.0)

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
- `I.OpenMWNative.toggleOverlay()` / `I.OpenMWNative.setOverlayBanner(text, ms)` / `I.OpenMWNative.setOverlayConfig(x, y, hexRgb)` (HUD hotkeys: **`F7`** toggle, **`F8`** 5 color themes, **`F9`** 4 corners; saved to `OpenMW_Plugins\overlay_config.ini`)
- `I.OpenMWNative.beep(hz, ms)` / `I.OpenMWNative.playSoundFile(path, vol)` / `I.OpenMWNative.rumble(l, r, ms)` / `I.OpenMWNative.flashWindow()`
- `I.OpenMWNative.isKeyDown(keyName)` / `I.OpenMWNative.getClipboard()` / `I.OpenMWNative.setClipboard(text)`
- `I.OpenMWNative.requestListFiles(dir)` / `I.OpenMWNative.requestReadFile(path)` / `I.OpenMWNative.writeTextFile(path, text)` / `I.OpenMWNative.getIoResult()`
- `I.OpenMWNative.reloadBridge()` / `I.OpenMWNative.reloadPlugins()`

## 2. Writing a Native C++20 Plugin (`src/openmw_native_api.h`)

Drop any compiled DLL exporting `OpenMWPlugin_Init` and `OpenMWPlugin_Shutdown` into `OpenMW_Plugins\`. Plugins are shadow-copied on load and hot-reload live when recompiled.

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
x86_64-w64-mingw32-g++ -O2 -shared -std=c++17 MyPlugin.cpp -Isrc -o OpenMW_Plugins\MyPlugin.dll -static-libgcc -static-libstdc++
```
