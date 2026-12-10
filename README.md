# OpenMW_NativeLoader (v2.5.0)

Native Windows x64 plugin loader (`version.dll` proxy), two-way OpenMW-Lua <-> C++20 bridge (`SDK v13`), transparent GDI+ overlay HUD, and live console inspector (`OpenMW_NativeMonitor.exe`) for **OpenMW 0.49, 0.50, and 0.51+**.

## Core Architecture
- **`version.dll` (Proxy Loader & SDK v13 Host):** Loads native C++20 `.dll` plugins from `OpenMW_Plugins\` with shadow-copy hot-reload (`reload.flag`) and exports `25` C++ SDK functions (`openmw_native_api.h`).
- **`OpenMW_LuaBridge.dll` + `lua_mod\OpenMW_NativeBridge` (`47` Lua Methods):** Shared-memory IPC + reactive `I.OpenMWNative.onEvent` router linking C++ plugins, `GLOBAL`/`PLAYER` scripts, and the HUD.
- **`OpenMW_MemoryLab.dll` & x64 VEH Crash-Guard:** Live PE section mapper, RVA hex byte prober (`MEM_PEEK`), and Vectored Exception Handler (`OpenMW_CrashGuard.log`) with 16-frame stack backtraces.
- **`OpenMW_PhysicsEngine.dll` (120 Hz Native C++20 Physics & Spatial Radar Engine):** Multi-threaded rigid-body ballistic solver, spatial radar telemetry (`physRadar`), and native `physics_impact` event emitter.
- **`OpenMW_Overlay.dll` (Transparent GDI+ HUD):** Real-time FPS sparkline, frame-time telemetry CSV recorder (`F11`), dual plugin progress bars, event toasts, and customizable hex hotkeys (`overlay_config.ini`).
- **`OpenMW_NativeMonitor.exe` (5-View Live Console Inspector):** Real-time memory map inspector, live `PLGCMD` dispatcher, event ring viewer, and on-disk `.ini` editor.

## In-Game Gameplay & Overlay Hotkeys
- **`F5`**: Cycle Native Quick-Actions (1: List Loaded DLLs, 2: Ping C++ Plugin, 3: Start Telemetry Recording, 4: Hot-Reload C++ Plugins).
- **`F6`**: Display persistent RPG Career Stats (`Kills`, `Best Hit DMG`, `Cells Visited`, `Sessions`) on the HUD banner and message box.
- **`F7`**: Toggle overlay visibility.
- **`F8`**: Cycle through 5 overlay accent themes.
- **`F9`**: Snap HUD across 4 screen corners.
- **`F10`**: Toggle compact Mini-HUD mode.
- **`F11`**: Toggle 250 ms CSV frame-time telemetry recording (`OpenMW_Plugins\overlay_telemetry.csv`).
- **Tactile Gameplay Loop:** Automatic 45 ms native hitstop + scaled XInput rumble on heavy strikes (`>= 15` DMG), persistent `CustomPluginTemplate.ini` records (`bestHit`, `killCount`, `totalDamage`, `cellsVisited`), and celebratory milestone banners.

## Quick Install
1. Download `OpenMW_NativeLoader-win64.zip` from [GitHub Releases](https://github.com/muahwii/OpenMW_NativeLoader/releases/latest) (or build via `.\build.ps1 -Deploy`).
2. Place `version.dll` next to `openmw.exe` and copy `OpenMW_Plugins\` into your OpenMW folder.
3. Enable `lua_mod\OpenMW_NativeBridge` in Mod Organizer 2.
4. See [API_REFERENCE.md](API_REFERENCE.md) to write Lua or C++ plugins.
