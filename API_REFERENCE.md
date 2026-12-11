# OpenMW_NativeLoader API Reference (v2.23.0)

Build native Windows x64 C++20 plugins and two-way OpenMW-Lua integrations without modifying or recompiling `openmw.exe`.

## 1. OpenMW-Lua Interface (`I.OpenMWNative`)

Enable `OpenMW_NativeBridge` in Mod Organizer 2, then import `openmw.interfaces`. Always guard calls with `if I.OpenMWNative then` so your mod degrades gracefully when `version.dll` is not installed:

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

### Complete `I.OpenMWNative` Reference (`player.lua` / `global.lua`)

| Category | Member | Signature / Return | Description |
| :--- | :--- | :--- | :--- |
| **Status & State** | `version` | `number` (`4`) | Bridge interface version. |
| | `sendPluginCommand(ch, pay)` | `ch: string, pay?: string` | Dispatches a command to a C++ plugin channel registered via `RegisterCommandListener`. |
| | `getPluginValue(key)` | `key: string -> string` | Reads a custom C++ plugin key published via `SetSharedState`. |
| | `isLoaded()` | `-> boolean` | Returns `true` when `OpenMW_LuaBridge.dll` is active. |
| | `getState()` | `-> table` | Returns the raw key-value bridge state table. |
| | `getExeBase()` | `-> string` | Hex base address of `openmw.exe` (e.g. `"0x7FF6..."`). |
| | `getQpcMicros()` | `-> number` | High-resolution `QueryPerformanceCounter` microseconds. |
| **Telemetry & Perf** | `getMouseVelocity()` | `-> { dx, dy, peakSpeed }` | Raw cursor delta and peak flick velocity (`px/s`). |
| | `getWindowMetrics()` | `-> { width, height, focused }` | OpenMW client dimensions and foreground focus state. |
| | `getSystemStats()` | `-> { ramMB, reloadCount }` | Process working-set RAM (`MB`) and reload counter. |
| | `getRenderMetrics()` | `-> { fps, frameMs, frames, targetFps }` | Live frame rate, frame time (`ms`), total frames, and FPS cap. |
| | `setTargetFps(fps)` | `fps: number` | Sets native frame-rate cap (`0` = uncapped). |
| **Overlay HUD** | `toggleOverlay()` | `()` | Toggles `OpenMW_Overlay.dll` visibility (`OV_TOGGLE`). |
| | `setOverlayBanner(txt, ms)` | `txt: string, ms?: number` | Displays a timed alert banner on the HUD (`OV_BANNER`). |
| | `setOverlayConfig(x, y, hexRgb)` | `x, y: number, hexRgb: string` | Moves HUD offset and sets hex RGB accent (`OV_CFG`). |
| **Hardware & OS** | `beep(f, ms)` | `f?: number, ms?: number` | Plays a Win32 tone (`hz`, duration `ms`). |
| | `playSoundFile(path, vol)` | `path: string, vol?: number` | Plays external audio via MCI (`vol` `0.0``1.0`). |
| | `rumble(l, r, ms)` | `l, r?: number, ms?: number` | Triggers XInput controller vibration (`0.0``1.0`). |
| | `flashWindow()` | `()` | Flashes the OpenMW taskbar icon when unfocused. |
| | `isKeyDown(name)` | `name: string -> boolean` | Polls async key state (e.g. `"F7"`, `"SHIFT"`, `"SPACE"`). |
| | `getClipboard()` | `-> string` | Reads current Windows clipboard text. |
| | `setClipboard(t)` | `t: string` | Writes single-line text to the Windows clipboard. |
| **Sandboxed File I/O** | `requestListFiles(subDir)` | `subDir?: string` | Lists files under `OpenMW_UserData\<subDir>`. |
| | `requestReadFile(relPath)` | `relPath: string` | Reads a text file from `OpenMW_UserData\<relPath>`. |
| | `writeTextFile(relPath, text)` | `relPath, text: string` | Writes text to `OpenMW_UserData\<relPath>`. |
| | `getIoResult()` | `-> string` | Returns the latest `LIST` or `FREAD` payload. |
| | `parsePresetText(raw)` | `raw: string -> table` | Parses `key=value` config text into typed Lua values. |
| **Memory & Reload** | `requestReadBytes(rva, len)` | `rva: string\|number, len?: number` | Requests a safe read of `len` bytes at module RVA. |
| | `requestScan(pat)` | `pat: string` | Scans `openmw.exe` for an IDA-style byte signature. |
| | `getExternalCommand()` | `-> seq, cmd` | Polls external IPC command sequence and payload. |
| | `reloadBridge()` | `()` | Re-syncs bridge state files (`RELOAD`). |
| | `reloadPlugins()` | `()` | Triggers plugin discovery and shadow-copy reload (`RELOAD_DLLS`). |

### Overlay HUD Configuration (`OpenMW_Plugins\overlay_config.ini`)
Created automatically next to `OpenMW_Overlay.dll` and persisted whenever HUD controls are toggled. Virtual-key codes use standard Win32 hex values (`0x01``0xFE`):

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
- `keyTheme` (default `0x77` / `F8`): Cycle through 5 accent color themes (`0``4`).
- `keyCorner` (default `0x78` / `F9`): Snap HUD across 4 screen corners (`0``3`).
- `keyMini` (default `0x79` / `F10`): Toggle compact Mini-HUD mode (`0` = full sparkline + flick bar, `1` = compact FPS/RAM bar).

## 2. Writing a Native C++20 Plugin (`sdk/openmw_native_api.h`)

Release archives include `sdk\openmw_native_api.h` (`OPENMW_NATIVE_API_VERSION 4`). Place any compiled x64 DLL exporting `OpenMWPlugin_Init` and `OpenMWPlugin_Shutdown` into `OpenMW_Plugins\`. Plugins are shadow-copied on load so you can recompile and hot-reload live.

### `OpenMWPluginAPI` Struct Reference

| Field / Function | Type / Signature | Description |
| :--- | :--- | :--- |
| `apiVersion` | `uint32_t` | Loader SDK version (`4` for `OPENMW_NATIVE_API_VERSION`). |
| `exeBase` | `uintptr_t` | Runtime base address of `openmw.exe` in memory. |
| `exeSize` | `size_t` | Image size of `openmw.exe` (`SizeOfImage`). |
| `Log` | `void (*)(const char* fmt, ...)` | Thread-safe printf logger writing to `OpenMW_NativeLoader.log`. |
| `FindPattern` | `uintptr_t (*)(const char* pattern)` | Scans `openmw.exe` for an IDA-style byte pattern (e.g. `"48 8B 05 ? ? ? ?"`). |
| `HookFunction` | `bool (*)(uintptr_t targetAddr, void* detourFn, void** outTrampoline, size_t stealBytes)` | Installs an x64 inline detour and writes a callable trampoline. |
| `UnhookFunction` | `bool (*)(uintptr_t targetAddr, void* trampoline, size_t stealBytes)` | Restores original bytes and frees the trampoline. |
| `ReadMemory` | `bool (*)(uintptr_t addr, void* outBuf, size_t len)` | Safely reads `len` bytes after verifying `VirtualQuery` commit/access. |
| `WriteMemory` | `bool (*)(uintptr_t addr, const void* data, size_t len)` | `VirtualProtect`-guarded memory write with `FlushInstructionCache`. |
| `SetSharedState` | `void (*)(const char* key, const char* value)` | Publishes a `key=value` entry into `Local\OpenMW_PluginState` for `I.OpenMWNative`. |
| `RegisterCommandListener` | `void (*)(const char* channel, OpenMWPluginCmdFn callback)` | Subscribes a C++ plugin callback to `I.OpenMWNative.sendPluginCommand(channel, payload)`. |
| `UnregisterCommandListener` | `void (*)(const char* channel)` | Removes a command listener during plugin shutdown or hot-reload. |

### Minimal C++20 Plugin (`examples/CustomPluginTemplate.cpp`)

```cpp
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api;
    if (!g_api) return false;
    if (g_api->Log) {
        g_api->Log("[CustomPlugin] Loaded! exeBase=0x%llX exeSize=%zu",
            (unsigned long long)g_api->exeBase, g_api->exeSize);
    }
    return true;
}

extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    if (g_api && g_api->Log) {
        g_api->Log("[CustomPlugin] Unloaded cleanly.");
    }
}
```

Compile from the extracted release archive using `examples\build_example.ps1` or directly with MinGW-w64:

```powershell
x86_64-w64-mingw32-g++ -O2 -shared -std=c++20 -Wall -Wextra -Werror CustomPluginTemplate.cpp -Isdk -o OpenMW_Plugins\CustomPluginTemplate.dll -static-libgcc -static-libstdc++
```

## 3. Building, Packaging & Verifying Checksums (`build.ps1`)

Build from source using PowerShell and MinGW-w64 (`-std=c++20 -Wall -Wextra -Werror`):

```powershell
.\build.ps1 -Clean -Package -Deploy
```

- `-Clean`: Removes `dist\` before compiling.
- `-Package`: Compiles PE version resources (`windres.exe`), builds all DLLs, verifies that `CHANGELOG.md` and `API_REFERENCE.md` match the active version and cover every symbol in `openmw_native_api.h` and `player.lua`, generates `dist\SHA256SUMS.txt`, and bundles `dist\OpenMW_NativeLoader-win64.zip`.
- `-Deploy`: Copies built binaries to both `C:\OpenMW 0.51.0` and the MO2 mod mirror folder.
- `-BumpVersion <X.Y.Z>`: Updates `src\version_info.rc`, `src\OpenMW_Overlay.cpp`, `README.md`, and `API_REFERENCE.md` to `vX.Y.Z` before building.

### Verifying Release Integrity (`SHA256SUMS.txt`)
Every build and GitHub release includes `SHA256SUMS.txt`. Verify extracted DLLs in PowerShell:

```powershell
Get-FileHash .\version.dll, .\OpenMW_Plugins\OpenMW_LuaBridge.dll, .\OpenMW_Plugins\OpenMW_Overlay.dll -Algorithm SHA256
Get-Content .\SHA256SUMS.txt
```
## SDK v5 Event Ring Buffer
- `EmitLuaEvent(channel, payload)` (C++ SDK v5): Emits a sequenced event into the 16-entry `Local\OpenMW_PluginEvent` ring buffer.
- `I.OpenMWNative.pollPluginEvents()` (Lua SDK v5): Drains unread `{ seq, channel, payload }` events emitted since the last poll.

## Overlay HUD PluginState Widgets (overlay_config.ini)
- `widgetKey` / `widgetLabel` / `widgetMax`: Binds slot 1 on the HUD to a `Local\OpenMW_PluginState` key (renders a live progress bar when `widgetMax > 0`).
- `widgetKey2` / `widgetLabel2` / `widgetMax2`: Binds slot 2 on the HUD to a second `Local\OpenMW_PluginState` key (500 ms mtime hot-reloaded).

## SDK v6 Persistent Plugin Config & Overlay Toast (v2.23.0)
- **GetPluginConfig(pluginName, key, defaultVal, outBuf, bufSize)**: Reads key=value from OpenMW_Plugins\<pluginName>.ini into outBuf (falling back to defaultVal).
- **SetPluginConfig(pluginName, key, value)**: Atomically updates or appends key=value in OpenMW_Plugins\<pluginName>.ini.
- **Overlay Event Ring Toast (showEventToast=1)**: OpenMW_Overlay.dll monitors Local\OpenMW_PluginEvent and displays new [channel] payload events on the HUD for 3 seconds.

## Lua SDK v6 Plugin Config Helpers (v2.23.0)
- **I.OpenMWNative.getPluginConfig(pluginName, key, defaultVal)**: Reads key from OpenMW_Plugins\<pluginName>.ini via shared state cache (triggering an async PLGCFG_GET load on first access and returning defaultVal until populated).
- **I.OpenMWNative.setPluginConfig(pluginName, key, value)**: Persists key=value into OpenMW_Plugins\<pluginName>.ini via PLGCFG_SET and updates cfg_<pluginName>_<key> immediately.

## Native Hotkey-to-PLGCMD Bindings (v2.23.0)
- **I.OpenMWNative.bindKeyCommand(hexVk, channel, payload)**: Writes indKey=<hexVk> and indCmd=<channel>|<payload> into OpenMW_Plugins\overlay_config.ini so OpenMW_Overlay.dll dispatches PLGCMD directly on key press with zero Lua polling overhead.

## Overlay CSV Telemetry Recorder (F11 / keyRecord) (v2.23.0)
- **keyRecord=0x7A (VK_F11)**: Toggles live 250 ms CSV frame-time & telemetry recording ([REC|Toast:ON/OFF] HUD indicator) to OpenMW_Plugins\overlay_telemetry.csv (	imestamp_ms,fps,frame_ms,ram_mb,flick_px_s).

## Lua Telemetry Recording Control (v2.23.0)
- **I.OpenMWNative.startTelemetryRecording()**: Starts 250 ms CSV frame-time recording in OpenMW_Overlay.dll ([REC] HUD indicator).
- **I.OpenMWNative.stopTelemetryRecording()**: Stops active CSV frame-time recording.
- **I.OpenMWNative.clearTelemetryLog()**: Truncates OpenMW_Plugins\overlay_telemetry.csv back to a clean CSV header row.

## SDK v7 Typed Config & Plugin Introspection (v2.23.0)
- **GetPluginConfigInt(pluginName, key, defaultVal) / SetPluginConfigInt(pluginName, key, value) / IncrementPluginConfigInt(pluginName, key, delta, defaultVal)**: Typed integer read, write, and atomic counter helpers over OpenMW_Plugins\<pluginName>.ini (SDK v8).
- **GetLoadedPluginCount() / GetLoadedPluginName(index, outBuf, bufSize)**: Enumerate active shadow-loaded native .dll plugins at runtime.
- **I.OpenMWNative.getPluginConfigInt(pluginName, key, defaultInt) / I.OpenMWNative.setPluginConfigInt(pluginName, key, intVal) / I.OpenMWNative.incrementPluginConfigInt(pluginName, key, delta, defaultInt)**: Lua SDK v8 typed integer config and counter helpers (42 Lua symbols).
- **I.OpenMWNative.onEvent(channel, callback) / I.OpenMWNative.offEvent(channel, callback?)**: Reactive C++ -> Lua event router (`*` wildcard supported, 44 Lua symbols) dispatched automatically across `GLOBAL` and `PLAYER` scripts.
- **I.OpenMWNative.getLoadedPlugins() / I.OpenMWNative.getCareerStats() / I.OpenMWNative.triggerHapticPulse(intensity, durationMs)**: SDK v9 runtime plugin introspection, persistent RPG combat/exploration stats query, and unified haptic feedback (`47` Lua symbols).
- **I.OpenMWNative.beginProfile(tag) / I.OpenMWNative.endProfile(tag) / I.OpenMWNative.getHotspots()**: SDK v10 sub-microsecond QPC Lua script profiler (`50` Lua symbols) that publishes `hotspotTop` / `hotspotUs` to `Local\OpenMW_PluginState` and triggers `[HOTSPOT]` HUD alerts on `>= 2.5 ms` frame spikes.
- **I.OpenMWNative.execLua(code)**: SDK v11 sandboxed runtime Lua evaluator & REPL (`51` Lua symbols) triggered directly from Lua or externally via `LUA_EXEC|<code>` over `Local\OpenMW_PluginCmd`, publishing `lastLuaEval` back to `Local\OpenMW_PluginState`.
- **I.OpenMWNative.spawnPhysicsBody(...) / applyPhysicsImpulse(...) / getPhysicsSnapshot()**: SDK v12 120 Hz C++20 native ballistic & spatial radar engine (`OpenMW_PhysicsEngine.dll`, `54` Lua symbols) emitting `physics_impact` events and streaming `physBodies` / `physStepUs` / `physRadar` to `Local\OpenMW_PluginState`.
- **I.OpenMWNative.peekMemoryRva(hexRva, len) / getPeInfo()**: SDK v13 live x64 PE header & raw instruction byte probe (`OpenMW_MemoryLab.dll`, `56` Lua symbols) paired with `version.dll`'s Vectored Exception Handler (`OpenMW_CrashGuard.log`).
- **I.OpenMWNative.callNative(fnName, arg) / bindNative(fnList)**: SDK v14 SKSE-style native C++ function binding (`RegisterNativeFunction`) & version-independent Address Library (`ResolveAddress` -> `OpenMW_AddressDB.ini`, `27` C++ symbols, `58` Lua symbols).

## Plugin Scaffolder (`examples/new_plugin.ps1`)
Generate and compile a new SDK v14 C++20 plugin in one command:
```powershell
.\examples\new_plugin.ps1 -Name MyPlugin -Compile
```


## SDK v15 AOB Signature Scanner & Allowlisted x64 RVA Caller (v2.23.0)
- **RegisterAllowedRva(rva)**: Explicitly allowlists an executable-section RVA in `openmw.exe` for `InvokeRva` / `I.OpenMWNative.invokeRva` (automatically registered by `ResolveAddress`).
- **InvokeRva(rva, sig, args, outRet)**: Invoke raw x64 Windows ABI engine functions by RVA with typed arguments (`i` = int64/ptr, `f` = double, `s` = const char*) and typed returns (`i`/`f`/`v`) via `OpenMWPluginAPI` (28 C++ API fields; engine targets must be allowlisted via `RegisterAllowedRva` / `ResolveAddress`).
- **I.OpenMWNative.scanPattern(symbolName, idaPattern)**: Resolve engine RVAs from `OpenMW_AddressDB.ini` (`pattern_<symbolName>=...` or `<exeSize>_<symbolName>=...`) with live IDA AOB pattern scanning and automatic INI caching.
- **I.OpenMWNative.invokeRva(rvaHex, sig, a1, a2, a3, a4)**: Dispatch `INVOKE_RVA` over the command bus to call raw x64 engine RVAs directly from OpenMW Lua (`60` Lua symbols).


## SDK v16 Background Worker Thread Pool (v2.23.0)
- **SubmitAsyncTask(taskId, funcName, arg)**: Queues a registered C++ native function onto `version.dll`'s dedicated C++20 worker thread (`OpenMWPluginAPI` SDK v16) so heavy background tasks never block the 25 ms command bus.
- **I.OpenMWNative.submitAsyncTask(taskId, fnName, arg)**: Dispatches `SUBMIT_ASYNC` from OpenMW Lua (`61` Lua symbols), stores output in `async_<taskId>` / `lastAsyncResult`, and emits the `async_task_done` reactive event (`<taskId>|<result>`) upon completion.

### Direct Lua VM Injected C Functions (v2.23.0)
- `I.OpenMWNative.getDirectFps()` -> `number`: Calls injected `_OpenMWNative_GetFps()` directly in OpenMW's `lua_State*` with zero file/shared-memory round-trips (falls back to `getRealFps()`).
- `I.OpenMWNative.pingDirectC(msg)` -> `string`: Calls injected `_OpenMWNative_Ping(msg)` directly in C and returns `"pong_from_native_c"` immediately.


## SDK v17 CSSE Synchronous C-VM Bridge, VTable Hook & Co-Save Persistence (v2.23.0)
- **InvokeNativeFunction(funcName, arg, outBuf, bufSize)**: Synchronously invokes a registered C++20 plugin function (`RegisterNativeFunction`) with bounded buffer output (`OpenMWPluginAPI` SDK v17, 32 C++ API fields).
- **HookVTable(vtable, slotIndex, detourFn, outOrigFn)**: Safely patches an x64 C++ virtual method table slot after `VirtualQuery` readability validation and `VirtualProtect` page-permission restoration.
- **WriteCoSaveRecord(saveSlot, fourcc, data, len) / ReadCoSaveRecord(saveSlot, fourcc, outBuf, bufSize)**: Atomic CSSE-style binary co-save persistence (`OpenMW_Plugins\cosaves\<slot>_<fourcc>.chitcosave`, magic `CHITCSV1`) with FourCC validation and temp-file swap (`MoveFileExA`).
- **Direct LuaJIT C-VM CSSE Globals (`_OpenMWNative_GetVersion`, `_OpenMWNative_Call`, `_OpenMWNative_Resolve`, `_OpenMWNative_WriteCoSave`, `_OpenMWNative_ReadCoSave`)**: Injected directly into OpenMW's `lua_State*` by `OpenMW_EngineHooks.dll` for zero-IPC-latency C++ calls and per-save persistence.- **First-Class `csse` Global LuaJIT Namespace (`csse.getVersion`, `csse.call`, `csse.resolve`, `csse.writeCoSave`, `csse.readCoSave`, `csse.isKeyDown`, `csse.consumeKey`, `csse.getFps`, `csse.getFrameMs`, `csse.ping`)**: Bound automatically into every `lua_State*` by `OpenMW_EngineHooks.dll`, including Win32 `WndProc` key interception (`csse.consumeKey(vk, true)`) before OpenMW/SDL processes keystrokes.
## SDK v18 CSSE Inter-Plugin Messaging, 12-Event Game Bus & Shared Interfaces (v2.23.0)
- **RegisterMessageListener(pluginName, callback) / SendPluginMessage(sender, targetPlugin, type, data, dataLen)**: SKSE/CSSE-style typed inter-plugin message routing (`CSSE_MSG_POST_LOAD`, `CSSE_MSG_SAVE_GAME`, `CSSE_MSG_LOAD_GAME`, `CSSE_MSG_DATA_LOADED`, `CSSE_MSG_USER`, plus `"*"` broadcast).
- **RegisterGameEventListener(eventName, callback) / DispatchGameEvent(eventName, sourceId, targetId, extra, value)**: Native C++20 event subscription for OpenMW gameplay events (`OnActorDeath`, `OnActorHit`, `OnWeaponSwing`, `OnSpellCast`, `OnItemEquipped`, `OnItemAdded`, `OnCellChanged`, `OnCombatStarted`, `OnCombatEnded`, `OnPlayerLevelUp`, `OnGameLoaded`, `OnGameSaved`).
- **ExposeSharedInterface(interfaceName, ifacePtr) / QuerySharedInterface(interfaceName) / IsPluginLoaded(pluginName)**: Cross-plugin C++ vtable/interface registry and runtime dependency verification (`OpenMWPluginAPI` SDK v18, 42 C++ API fields).
## SDK v19 CSSE Plugin Query Manifests & Native Console Command Registry (v2.23.0)
- **OpenMWPlugin_Query(api, outInfo) / CSSEPluginInfo**: Optional pre-init export allowing C++20 plugins to declare `name`, `author`, `version`, `minSdkVersion`, and comma-separated `requiredPlugins` dependencies verified by `version.dll` before `OpenMWPlugin_Init`.
- **RegisterConsoleCommand(cmdName, helpText, callback) / ExecuteConsoleCommand(cmdLine, outReply, replySize)**: Native C++20 console command registration (`csse_ver`, `csse_help`, plus custom plugin `csse_*` commands) callable directly from Morrowind's `~` console and via `csse.execConsole(cmdLine)` in LuaJIT (`OpenMWPluginAPI` SDK v19, 44 C++ API fields).
## SDK v20 CSSE Engine Actor, Inventory & World State Bridge + Main-Thread Task Queue (v2.23.0)
- **GetPlayerSnapshot(outSnap) / CSSEPlayerSnapshot**: Live player vitals (`health`, `maxHealth`, `magicka`, `maxMagicka`, `fatigue`, `maxFatigue`), `gameHour`, `isExterior`, `cellName`, and `equippedWeapon` streamed to C++20 plugins (`csse::Actor::GetPlayer`).
- **ModActorVital(actorId, vitalName, delta) / GiveItem(actorId, recordId, count) / CastSpell(casterId, spellId, targetId)**: Safe C++20 actor vital, inventory, and spell bridge (`csse::Actor`).
- **SetGameWeather(weatherId) / SetTimeScale(scale) / QueueMainThreadTask(taskFn, userData)**: Safe world-state control and synchronous game-frame task scheduling (`csse::World`, `OpenMWPluginAPI` SDK v20, 51 C++ API fields).