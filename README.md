# OpenMW_NativeLoader (v2.21.0)

**SKSE-style native C++20 plugin loader (`version.dll` proxy), two-way OpenMW-Lua bridge (`CSSE SDK v19`), and transparent performance/gameplay HUD for OpenMW 0.49, 0.50, and 0.51+ on Windows x64.**

No recompiling `openmw.exe` required--drop in `version.dll`, enable the bridge mod, and get native plugins, controller haptics, Alt-Tab FPS power saving, and a live frame-time overlay out of the box.

## What You Get Out of the Box
- **Transparent Performance & Telemetry HUD (`OpenMW_Overlay.dll`):** Live FPS counter, 60-sample frame-time sparkline, mouse flick meter, and one-key CSV frame-time recording (`F11` -> `OpenMW_Plugins\overlay_telemetry.csv`).
- **Tactile Gameplay Feel (`OpenMW_NativeBridge`):**
  - **Combat Impact & Haptics:** XInput controller rumble + 45 ms native impact hitstop on heavy strikes (`>= 15` DMG).
  - **Low-Health Heartbeat Pulse:** Subtle controller double-pulse when health drops below 25%.
  - **Smart Rolling `.omwsave` Backups & Crash-Trap Alerts:** Automatically backs up your newest save file to `OpenMW_Plugins\save_backups\` (keeping the last 3 saves) during cell transitions every 10 minutes, and alerts you on next launch if the x64 VEH Crash-Guard trapped a fault.
  - **Alt-Tab GPU Power Saver:** Automatically caps FPS to `30` when OpenMW loses window focus and restores your full FPS cap when you tab back in.
  - **Persistent Career Stats & Milestones:** Tracks kills, personal-best hit damage, cells visited, and unlocks across sessions (`F6` to view anytime).
- **Native C++20 Plugin Ecosystem (`CSSE SDK v19` -- 44 C++ symbols, csse.* LuaJIT C-VM table, 12-event native bus & .chitcosave persistence):**
  - Includes `OpenMW_PhysicsEngine.dll` (120 Hz native ballistic/spatial solver), `OpenMW_MemoryLab.dll` (live PE/RVA hex prober), `version.dll` x64 VEH Crash-Guard (`OpenMW_CrashGuard.log`), and `OpenMW_NativeMonitor.exe` (live console inspector).
  - Full static auditing & live zero-copy shared-memory link in **[ChitScript](https://github.com)**.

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


## Compatibility & Mod Manager Setup
- **OpenMW Versions:** Compatible with **OpenMW 0.48, 0.49, 0.50, and 0.51+ (Windows x64)** with automatic runtime feature detection.
- **Mod Organizer 2 & Vortex:** Automatically detects MO2 `--config` profile paths, `LOCALAPPDATA\openmw`, `Documents\My Games\OpenMW`, and staging folders.
- **Linux / Steam Deck (Proton / Wine):** Works with Windows `openmw.exe` under Proton/Wine by setting launch options to `WINEDLLOVERRIDES="version=n,b" %command%`.

## 30-Second Quick Install
1. Download **`OpenMW_NativeLoader-win64.zip`** from [GitHub Releases](https://github.com).
2. Extract **`version.dll`** and the **`OpenMW_Plugins\`** folder directly into your OpenMW installation folder (next to `openmw.exe`).
3. Copy **`lua_mod\OpenMW_NativeBridge`** into your mods folder and enable **`OpenMW_NativeBridge`** in Mod Organizer 2 (or `openmw.cfg`).
4. Launch OpenMW--see [API_REFERENCE.md](API_REFERENCE.md) if you want to write your own C++20 or OpenMW-Lua plugins.
