# OpenMW_NativeLoader — CSSE (v2.24.0 / CSSE SDK v20)

**SKSE/OBSE-style native C++20 Script Extender (`version.dll` proxy), two-way OpenMW-Lua C-VM bridge (`csse.*`), and transparent performance/gameplay HUD for OpenMW 0.49, 0.50, and 0.51+ on Windows x64.**

No recompiling `openmw.exe` required—drop in `version.dll`, enable `OpenMW_NativeBridge`, and build or run native C++20 plugins with inter-plugin messaging, a 12-event game bus, atomic `.chitcosave` binary persistence, Win32 `WndProc` key interception, and direct LuaJIT 5.1 C-VM bindings.

## CSSE Native Extension Architecture (`CSSE SDK v20`)
- **Inter-Plugin Messaging & Lifecycle Broadcasts (`SendPluginMessage`, `RegisterMessageListener`):** Typed unicast or `"*"` broadcast routing (`CSSE_MSG_POST_LOAD`, `CSSE_MSG_SAVE_GAME`, `CSSE_MSG_LOAD_GAME`, `CSSE_MSG_DATA_LOADED`, `CSSE_MSG_USER`).
- **12-Event Native Game Event Bus (`RegisterGameEventListener`, `DispatchGameEvent`):** Subscribe directly in C++20 to OpenMW gameplay events (`OnActorDeath`, `OnActorHit`, `OnWeaponSwing`, `OnSpellCast`, `OnItemEquipped`, `OnItemAdded`, `OnCellChanged`, `OnCombatStarted`, `OnCombatEnded`, `OnPlayerLevelUp`, `OnGameLoaded`, `OnGameSaved`).
- **Shared Native C++ Interfaces & Dependency Negotiation (`OpenMWPlugin_Query`, `ExposeSharedInterface`, `QuerySharedInterface`):** Plugins declare `CSSEPluginInfo` (`name`, `author`, `version`, `minSdkVersion`, `requiredPlugins`) and publish versioned C++ vtable/struct interfaces across mods.
- **Atomic `.chitcosave` Binary Persistence (`WriteCoSaveRecord`, `ReadCoSaveRecord`):** Per-save FourCC binary chunks (`OpenMW_Plugins\cosaves\<slot>_<fourcc>.chitcosave`) written atomically via temp-file swap (`MoveFileExA`) without bloating `.omwsave`.
- **Direct LuaJIT 5.1 `csse.*` Global C-VM Namespace (`OpenMW_EngineHooks.dll`):** Zero-IPC-latency C functions injected directly into every OpenMW `lua_State*`:
  - `csse.getVersion()`, `csse.call(fnName, arg)`, `csse.resolve(sym, idaPattern)`
  - `csse.writeCoSave(slot, fourcc, data)`, `csse.readCoSave(slot, fourcc)`
  - `csse.isKeyDown(vk)`, `csse.consumeKey(vk, enabled)` (Win32 `WndProc` key interception before OpenMW/SDL sees the keystroke)
  - `csse.execConsole(cmdLine)`, `csse.getFps()`, `csse.getFrameMs()`, `csse.ping(msg)`
- **Native `~` Console Command Registry (`RegisterConsoleCommand`):** Register custom C++20 console commands (`csse_ver`, `csse_help`, and custom `csse_*` mod commands) executable from Morrowind's `~` console.
- **Header-Only CSSE Common Library (`src/csse_common.h`) & 1-Command Scaffolder:**
  ```powershell
  .\examples\new_plugin.ps1 -Name MyCombatPlugin -Compile
  ```
  Provides `csse::Runtime`, `csse::ScopedVTableHook` (RAII `VirtualQuery`-guarded vtable hooking), `csse::CoSave::WriteStruct<T>` / `ReadStruct<T>`, and `csse::Config`.

## Built-In Runtime Modules & HUD
- **Transparent Telemetry HUD (`OpenMW_Overlay.dll`):** Live FPS counter, 60-sample frame-time sparkline, mouse flick meter, and CSV frame-time recording (`F11` -> `OpenMW_Plugins\overlay_telemetry.csv`).
- **Tactile Gameplay Feel (`OpenMW_NativeBridge`):** XInput combat haptics + 45 ms hitstop (`>= 15` DMG), low-HP heartbeat pulse, rolling `.omwsave` backups, Alt-Tab 30 FPS power saver, and persistent career stats (`F6`).
- **Native Solver, Memory Lab & Crash-Guard:** `OpenMW_PhysicsEngine.dll` (120 Hz ballistic/spatial solver), `OpenMW_MemoryLab.dll` (PE/RVA hex prober), `version.dll` x64 VEH Crash-Guard (`OpenMW_CrashGuard.log`), and `OpenMW_NativeMonitor.exe`.
- **First-Class Compiler & IDE Integration:** Full static validation and live shared-memory telemetry in **[ChitScript](https://github.com)**.

## In-Game Hotkeys

| Key | Action |
| :--- | :--- |
| **`F4`** | Toggle In-Game Gameplay Settings (`Impact Hitstop`, `Combat Rumble`, `Alt-Tab 30FPS Saver`, `Low-HP Heartbeat`) |
| **`F5`** | Cycle Native Quick-Actions (List Loaded DLLs, Ping C++ Plugin, Start Telemetry Recording, Hot-Reload DLLs) |
| **`F6`** | Show Persistent Career Stats Banner (`Kills`, `Best Hit DMG`, `Cells Visited`, `Sessions`) |
| **`F7`** | Toggle Overlay HUD Visibility |
| **`F8`** | Cycle 5 Overlay Accent Themes |
| **`F9`** | Snap Overlay Across 4 Screen Corners |
| **`F10`** | Toggle Compact Mini-HUD Mode |
| **`F11`** | Start / Stop 250 ms CSV Frame-Time Telemetry Recording |

## Compatibility & 30-Second Quick Install
- **OpenMW Versions:** Compatible with **OpenMW 0.48, 0.49, 0.50, and 0.51+ (Windows x64)**, Mod Organizer 2, Vortex, and Linux/Steam Deck Proton (`WINEDLLOVERRIDES="version=n,b" %command%`).
1. Download **`OpenMW_NativeLoader-win64.zip`** from [GitHub Releases](https://github.com).
2. Extract **`version.dll`** and **`OpenMW_Plugins\`** directly into your OpenMW folder (next to `openmw.exe`).
3. Copy **`lua_mod\OpenMW_NativeBridge`** into your mods folder and enable **`OpenMW_NativeBridge`** in Mod Organizer 2 (or `openmw.cfg`).
4. See [API_REFERENCE.md](API_REFERENCE.md) and `src/csse_common.h` to build your own C++20 CSSE plugins.