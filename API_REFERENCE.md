# OpenMW_NativeLoader API Reference (v1.4.0-wip)

## 1. Lua Interface (`I.OpenMWNative`)
Always guard calls so your mod works seamlessly even if `version.dll` is not installed:
```lua
if I.OpenMWNative then
    I.OpenMWNative.setOverlayBanner("HELLO MORROWIND!", 2000)
end
```

### Telemetry & State
- `I.OpenMWNative.version` (`number`): Bridge API version (`2`).
- `I.OpenMWNative.isLoaded()` -> `boolean`: Returns `true` when `OpenMW_LuaBridge.dll` is active.
- `I.OpenMWNative.getExeBase()` -> `string`: Hex base address of `openmw.exe` (e.g., `"0x7FF7C85F0000"`).
- `I.OpenMWNative.getQpcMicros()` -> `number`: Hardware `QueryPerformanceCounter` timestamp in microseconds.
- `I.OpenMWNative.getMouseVelocity()` -> `{ dx, dy, peakSpeed }`: High-rate Win32 cursor velocity (`px/s`).
- `I.OpenMWNative.getState()` -> `table`: Raw key-value telemetry state table.

### Audio, Input & Window Feedback
- `I.OpenMWNative.beep(freqHz, durationMs)`: Plays non-blocking Win32 audio cue.
- `I.OpenMWNative.playSoundFile(absPath, volume0to1)`: Polyphonic external WAV/MP3 playback via Windows MCI.
- `I.OpenMWNative.isKeyDown(keyName)` -> `boolean`: Polls `"SHIFT"`, `"CTRL"`, `"ALT"`, `"MOUSE4"`, `"MOUSE5"`, `"F6"`, `"F7"`, `"F8"`, `"F10"`, `"F12"`.
- `I.OpenMWNative.rumble(left0to1, right0to1, durationMs)`: XInput controller vibration.
- `I.OpenMWNative.flashWindow()`: Flashes the OpenMW taskbar window.

### Native Click-Through Overlay (`OpenMW_Overlay.dll`, `F11` Toggle)
- `I.OpenMWNative.toggleOverlay()`: Toggles native Win32 HUD overlay visibility.
- `I.OpenMWNative.setOverlayBanner(text, durationMs)`: Displays a temporary callout banner on the native overlay.
- `I.OpenMWNative.setOverlayConfig(x, y, hexRgb)`: Moves overlay `(x, y)` inside client area and sets accent color (e.g., `"FF4A4A"`).

### Clipboard, Sandboxed Disk I/O & Memory
- `I.OpenMWNative.getClipboard()` / `I.OpenMWNative.setClipboard(text)`
- `I.OpenMWNative.requestListFiles(subDir)` / `I.OpenMWNative.requestReadFile(relPath)` / `I.OpenMWNative.writeTextFile(relPath, text)` / `I.OpenMWNative.getIoResult()` (scoped strictly to `<OpenMW_Root>\OpenMW_UserData\`)
- `I.OpenMWNative.parsePresetText(raw)` -> `table`: Parses `key=value` text into typed Lua booleans, numbers, and strings.
- `I.OpenMWNative.requestReadBytes(rvaHex, len)` / `I.OpenMWNative.requestScan(aobPattern)`
- `I.OpenMWNative.reloadBridge()` / `I.OpenMWNative.reloadPlugins()`

## 2. C++ Plugin SDK (`src/openmw_native_api.h`)
Compile any `.cpp` with `x86_64-w64-mingw32-g++ -shared -O2 -std=c++17 MyPlugin.cpp -Isrc -o MyPlugin.dll -static` and drop it into `OpenMW_Plugins\`.