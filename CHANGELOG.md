## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.15.0
- **SDK v16 C++20 Background Worker Thread Pool (`SubmitAsyncTask` / `I.OpenMWNative.submitAsyncTask`):** Added a dedicated `std::thread` + `std::condition_variable` worker queue in `version.dll` so native C++ tasks execute asynchronously off the command-bus thread, publish results to `async_<taskId>`, and emit `async_task_done` reactive events back to Lua (`61` Lua methods).

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.14.0
- **Non-Blocking XInput Controller Rumble (`RUMBLE|<left>|<right>|<ms>`):** Added `XInputSetState` motor control and automatic `GetTickCount64()` timed motor shutoff in `OpenMW_LuaBridge.cpp`'s worker loop (with clean zero-motor reset on shutdown) so `I.OpenMWNative.rumble(...)` and `Precision & Momentum` haptics drive XInput controllers without blocking the bridge thread.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.13.0
- **Security & FFI Hardening for `InvokeRva` / `I.OpenMWNative.invokeRva`:** Added PE `IMAGE_SCN_MEM_EXECUTE` section validation and an explicit RVA allowlist (`RegisterAllowedRva(rva)` on `OpenMWPluginAPI` + automatic registration via `ResolveAddress` / `OpenMW_AddressDB.ini`), strict signature validation in both Lua and C++, and `nil`-safe positional argument preservation in `invokeRva`.
- Clarified `API_REFERENCE.md` wording to distinguish `OpenMWPluginAPI` methods from OpenMW engine symbols.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.12.0
- **SDK v15 AOB Pattern Database & Multi-Arg x64 RVA Caller (`28` C++ symbols, `60` Lua methods):** Added `pattern_<symbolName>=<IDA AOB>` auto-resolution and caching in `OpenMW_AddressDB.ini`, `InvokeRva` in `OpenMWPluginAPI`, and `I.OpenMWNative.scanPattern(...)` / `I.OpenMWNative.invokeRva(...)` in `OpenMW_NativeBridge`.
- Fixed a newline escaping edge case in `I.OpenMWNative.callNative(...)` across `player.lua` and `global.lua`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.11.0
- Added `examples/new_plugin.ps1` one-command C++20 SDK v14 plugin scaffolder (`-Name`, `-OutDir`, `-Compile`, `-InstallDir`) with built-in `RegisterCommandListener`, `RegisterNativeFunction`, `EmitLuaEvent`, and `GetPluginConfigInt` boilerplate.
- Synced `OpenMW_Overlay.cpp` HUD title version bumping in `build.ps1` and verified `F7`?`F10` persistent `overlay_config.ini` auto-saving.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.10.0
- **Universal Compatibility Pass (MO2 `--config` CLI, Vortex, OpenMW 0.48?0.51+ & Proton/Wine):** Added `--config` command-line profile detection and staging-folder fallback in `OpenMW_LuaBridge.cpp`, guarded `openmw.types` with `pcall` in `player.lua` for OpenMW 0.48 backwards compatibility, and documented MO2, Vortex, and Proton `WINEDLLOVERRIDES` setup in `README.md`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.9.0
- **SKSE-Style Address Library (`ResolveAddress` -> `OpenMW_AddressDB.ini`) & Native C++ Function Binding (`RegisterNativeFunction` / `callNative` / `bindNative` ? SDK v14, 27 C++ symbols, 58 Lua symbols):** Added version-independent RVA caching keyed by host `SizeOfImage` in `OpenMW_Plugins\OpenMW_AddressDB.ini` so C++ plugins survive OpenMW updates without hardcoded offsets, plus direct C++ function registration callable from OpenMW-Lua via `I.OpenMWNative.callNative()` and `bindNative()`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.8.0
- **Smart Rolling `.omwsave` Save-Protection & Next-Launch Crash-Trap Alerts:** Added `BACKUP_SAVE` in `OpenMW_LuaBridge.cpp` (automatically copying the newest `.omwsave` into `OpenMW_Plugins\save_backups\` and pruning to the 3 most recent backups on cell transitions every 10 minutes) plus automatic next-launch HUD & message alerts when `OpenMW_CrashGuard.log` trapped a previous crash.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.7.0
- **In-Game `F4` Gameplay Settings Toggle & Persistent `.ini` Flags:** Added `F4` live toggle cycler in `player.lua` allowing players to enable/disable `Impact Hitstop` (`cfgHitstop`), `Combat Rumble` (`cfgRumble`), `Alt-Tab 30FPS Saver` (`cfgAltTab`), and `Low-HP Heartbeat` (`cfgHeartbeat`) directly in-game without editing text files.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.6.0
- **Alt-Tab Auto-FPS Power Saver, Low-Health Heartbeat Haptics & 2.0 Launch README:** Added automatic 30 FPS focus-loss power saving in `player.lua` (restoring configured FPS cap on focus regain), subtle XInput heartbeat pulses below 25% health, and a clean Reddit-ready `README.md`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.5.0
- **x64 Vectored Exception Handler (VEH) Crash-Guard & Live PE/RVA Memory Lab (`OpenMW_MemoryLab.dll` ? SDK v13, 56 Lua Symbols):** Added `AddVectoredExceptionHandler` in `version.cpp` capturing faulting module, RVA, CPU registers, and 16-frame stack backtraces to `OpenMW_CrashGuard.log`, added `OpenMW_MemoryLab.dll` for live 64-bit PE header parsing (`peEntryRva`, `peSections`) and RVA machine-code byte inspection (`MEM_PEEK` / `peekMemoryRva` / `getPeInfo`), and resolved `-Werror` formatting warnings in `OpenMW_PhysicsEngine.cpp`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.4.0
- **120 Hz Native C++20 Physics & Spatial Radar Engine (`OpenMW_PhysicsEngine.dll` ? SDK v12, 54 Lua Symbols):** Added multi-threaded 120 Hz rigid-body ballistic trajectory & collision solver (`PHYS_SPAWN`, `PHYS_IMPULSE`, `PHYS_PLAYER`, `PHYS_CLEAR`), Lua APIs (`spawnPhysicsBody`, `applyPhysicsImpulse`, `getPhysicsSnapshot`), `physics_impact` event callbacks, and live spatial radar telemetry (`physRadar`, `physBodies`, `physStepUs`) in `Local\OpenMW_PluginState`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.3.0
- **SDK v11 (`OPENMW_NATIVE_API_VERSION 11`, 25 C++ symbols, 51 Lua symbols) ? Live Runtime Lua Hot-Patching & REPL:** Added `I.OpenMWNative.execLua(code)` with sandboxed `PLAYER`/`GLOBAL` environment access (`I`, `api`, `ui`, `self`, `types`), wired `LUA_EXEC|<code>` shared-memory command routing through `CustomPluginTemplate.dll` -> `OpenMW_LuaBridge.dll`, and published live evaluation results (`lastLuaEval`) back to `Local\OpenMW_PluginState`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.2.0
- **SDK v10 (`OPENMW_NATIVE_API_VERSION 10`, 25 C++ symbols, 50 Lua symbols) & Zero-Copy Lua Profiler:** Added `I.OpenMWNative.beginProfile(tag)`, `endProfile(tag)`, and `getHotspots()` in `player.lua` and `global.lua`, added `PROF|<tag>|<micros>` handling in `OpenMW_LuaBridge.cpp` to publish `hotspotTop` / `hotspotUs` to `Local\OpenMW_PluginState` for external live inspection (ChitScript / NativeMonitor), and added automatic `[HOTSPOT]` HUD alerts on `>= 2.5 ms` frame spikes.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.1.0
- **In-Game `F5` Quick-Action Wheel, Combat Danger HUD Tint & Persistent RPG Achievements:** Added `F5` quick-action cycler in `player.lua` (list loaded DLLs, ping C++ plugins, start telemetry recording, hot-reload DLLs), dynamic Combat Crimson border tint + `[COMBAT]` badge in `OpenMW_Overlay.dll` on active combat hits, and persistent `CustomPluginTemplate.ini` achievement unlocks (`FIRST BLOOD`, `EXPLORER`, `HEAVY HITTER`, `SLAYER`).

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v2.0.0
- **Major Release ? SDK v9 (`OPENMW_NATIVE_API_VERSION 9`, 25 C++ symbols, 47 Lua symbols):** Published active `.dll` plugin list (`loadedPlugins`) from `version.dll` on load and hot-reload, added `I.OpenMWNative.getLoadedPlugins()`, `I.OpenMWNative.getCareerStats()`, and `I.OpenMWNative.triggerHapticPulse(intensity, durationMs)` in `player.lua` and `global.lua`, added the **`F6` Career Stats HUD hotkey**, and updated `README.md` with the complete architecture and gameplay guide.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.50.0
- **Tactile Gameplay Mechanics (45ms Impact Hitstop, Scaled Rumble, Killstreaks & Personal-Best Hit Records):** Added native 45ms hitstop (`setTargetFps(22)` -> restore) + heavy XInput rumble on `>=15` DMG strikes, persistent `totalDamage`, `bestHit`, and `killCount` tracking in `CustomPluginTemplate.ini`, `milestone_reached` celebratory HUD banners (`NEW RECORD HIT` / `5-KILL STREAK`), and cell-transition HUD banners.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.49.0
- **Live Gameplay Event Loop (`cell_changed` + `I.Combat.addOnHitHandler` + Dual HUD Gauges):** `player.lua` automatically reports cell transitions (`cell_changed`) and triggers XInput rumble on `combat_ack`, `global.lua` hooks `I.Combat.addOnHitHandler` to dispatch `combat_hit` packets to C++ plugins, `CustomPluginTemplate.dll` persists `cellsVisited` and `combatHits` counters in `CustomPluginTemplate.ini`, and `OpenMW_Overlay.dll` auto-binds Widget 2 to `Combat Hits`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.48.0
- **Unified Reactive Event Router (`I.OpenMWNative.onEvent` / `offEvent`):** Added declarative channel subscriptions (`onEvent(channel, fn)` and `offEvent(channel, fn?)` with `*` wildcard support, `44` Lua symbols) in `player.lua` and `global.lua`, automatic `GLOBAL` -> `PLAYER` forwarding of C++ `EmitLuaEvent` packets, and refactored `OpenMW_NativeBridge` to use `I.OpenMWNative.onEvent("custom_pong", ...)` as the primary reactive handshake.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.47.0
- **Unified Cross-Plugin Loop (`CustomPluginTemplate.dll` ? `OpenMW_NativeBridge` ? `OpenMW_Overlay.dll`):** `player.lua` now automatically dispatches `custom_ping` on `onInit` when `CustomPluginTemplate.dll` is active, listens for `custom_pong` via `OpenMWNative_PluginEvent` to increment `linkedHandshakes` in `OpenMW_NativeBridge.ini` and display a confirmation HUD banner, and `OpenMW_Overlay.dll` auto-binds its primary widget bar to `Plugin Pings` (`customPluginPings`) when `widgetKey` is unset.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.46.0
- **Active SDK v8 `CustomPluginTemplate.dll` Demo & Deployment:** Upgraded `examples/CustomPluginTemplate.cpp` to track persistent `sessionCount` and `pingCount` counters in `OpenMW_Plugins\CustomPluginTemplate.ini` via `IncrementPluginConfigInt`, publish live counters (`customPluginSessions`, `customPluginPings`) to `PluginState`, emit `pong#<count>:<payload>` events, and deploy `CustomPluginTemplate.dll` into `OpenMW_Plugins\`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.45.0
- **SDK v8 Atomic Integer Config Counter (`IncrementPluginConfigInt` / `incrementPluginConfigInt`):** Upgraded `OPENMW_NATIVE_API_VERSION` to `8` (`25` C++ symbols, `42` Lua symbols) with `IncrementPluginConfigInt(pluginName, key, delta, defaultVal)` in C++ and `I.OpenMWNative.incrementPluginConfigInt(pluginName, key, delta, defaultInt)` in Lua.

﻿## v1.44.0
- **SDK v7 Typed Config & Runtime Plugin Introspection (GetPluginConfigInt, SetPluginConfigInt, GetLoadedPluginCount, GetLoadedPluginName):** Upgraded OPENMW_NATIVE_API_VERSION to 7 (24 C++ symbols, 41 Lua symbols) with typed integer INI helpers and sibling .dll plugin discovery.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.43.0
- **Lua Telemetry Recording Control (startTelemetryRecording / stopTelemetryRecording / clearTelemetryLog):** Added TEL_START, TEL_STOP, and TEL_CLEAR bridge commands (39 Lua symbols) so OpenMW Lua scripts can programmatically start, stop, and reset OpenMW_Plugins\overlay_telemetry.csv benchmarks.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.42.0
- **Overlay CSV Telemetry Recorder (F11 / keyRecord=0x7A):** Added keyRecord hotkey support in OpenMW_Overlay.dll to toggle 250 ms CSV profiling (OpenMW_Plugins\overlay_telemetry.csv with 	imestamp_ms,fps,frame_ms,ram_mb,flick_px_s) and display a [REC] indicator in the HUD header.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.41.0
- **Native Hotkey-to-PLGCMD Bindings (indKey / indCmd & I.OpenMWNative.bindKeyCommand):** Added indKey and indCmd support in OpenMW_Overlay.dll (overlay_config.ini) plus I.OpenMWNative.bindKeyCommand(hexVk, channel, payload) (36 Lua methods) to trigger plugin commands directly on native key press without Lua polling.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.40.0
- **Monitor View [5] Plugin Config Inspector & [I] Set INI (OpenMW_NativeMonitor.exe):** Added View [5] Config & Log to inspect OpenMW_Plugins\*.ini files and OpenMW_NativeLoader.log live, plus [I] Set INI to write plugin config keys on disk and dispatch PLGCFG_SET to OpenMW.
- **Overlay Toast Status (OpenMW_Overlay.dll):** Added [Toast:ON/OFF] indicator to the HUD header bar.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.39.0
- **Lua SDK v6 Plugin Config (getPluginConfig / setPluginConfig):** Upgraded OpenMW_LuaBridge.cpp, player.lua, and global.lua to ersion = 6 (35 Lua symbols) with PLGCFG_GET and PLGCFG_SET handlers backed by OpenMW_Plugins\<PluginName>.ini.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.38.0
- **SDK v6 Persistent Plugin Config (GetPluginConfig / SetPluginConfig):** Upgraded OPENMW_NATIVE_API_VERSION to 6 in src\openmw_native_api.h and src\version.cpp so native plugins persist key=value settings in OpenMW_Plugins\<PluginName>.ini.
- **Overlay Event Ring Toast (OpenMW_Overlay.dll):** Added read-only Local\OpenMW_PluginEvent subscription (showEventToast=1 in overlay_config.ini) to flash incoming [channel] payload events on the in-game HUD for 3 seconds.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.37.2
- **Fix:** Implemented ReadLogTail() in src\OpenMW_NativeMonitor.cpp to stream the trailing lines of OpenMW_NativeLoader.log into OpenMW_Monitor_Snapshot.txt and removed stray core.py artifacts.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.37.1
- **Fix:** Added forward declaration for ReadLogTail above WriteDiagnosticSnapshot in src\OpenMW_NativeMonitor.cpp so snapshot export compiles cleanly under -Wall -Wextra -Werror.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.37.0
- **GLOBAL Script SDK v5 Event Bus (global.lua):** Upgraded global.lua to ersion = 5 with pollPluginEvents(), automatic OpenMWNative_PluginEvent global event broadcasting in onUpdate, and OpenMWNative_SendCommand event handler support.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.36.0
- **Monitor [K] Clear Log Hotkey & Overlay Widget Reference:** Added [K] in `OpenMW_NativeMonitor.exe` to truncate `OpenMW_NativeLoader.log` during live hot-reload sessions and documented dual-slot `overlay_config.ini` widget keys in `API_REFERENCE.md`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.35.0
- **Automated SDK v5 C++20 ABI & Struct Layout Test Suite (-Test):** Added `.\build.ps1 -Test` (static_assert verification of `OPENMW_NATIVE_API_VERSION == 5` and `OpenMWPluginAPI` field offsets) and enabled -Test in GitHub Actions `build.yml`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.34.0
- **One-Key Diagnostic Snapshot Export ([D] Dump Snapshot):** Added [D] hotkey in `OpenMW_NativeMonitor.exe` to export full shared-memory telemetry, `Local\OpenMW_PluginState`, `Local\OpenMW_PluginCmd` history, `Local\OpenMW_PluginEvent` ring buffer, loaded DLLs, and `OpenMW_NativeLoader.log` tail to `OpenMW_Monitor_Snapshot.txt`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.33.0
- **Live Loader Log View ([5] Log in OpenMW_NativeMonitor.exe):** Added a 5th interactive view tailing `OpenMW_NativeLoader.log` (shadow-loads, hot-reloads, and plugin `Log()` output) with [S]/[X] live filtering.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.32.0
- **SDK v5 Example Binary & Monitor Quick-Ping ([E]):** Compiled `examples\CustomPluginTemplate.dll` in `build.ps1` for release packages and added [E] Ping (PLGCMD|custom_ping|monitor_test) to `OpenMW_NativeMonitor.exe` for one-key round-trip SDK v5 verification.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.31.0
- **Dual-Slot & Progress-Bar Overlay Widgets (OpenMW_Overlay.dll):** Added `widgetKey2` / `widgetLabel2` plus optional numeric `widgetMax` / `widgetMax2` progress-bar rendering in `overlay_config.ini` (500 ms hot-reloaded) bound directly to `Local\OpenMW_PluginState`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.30.0
- **Automated ChitScript CI Audit:** Added a `ChitScript --cli lua_mod/OpenMW_NativeBridge --fail-on-warn` step to GitHub Actions `build.yml` so every commit and release validates Lua bridge compatibility automatically.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.29.0
- **PluginState-Bound Overlay Widget (OpenMW_Overlay.dll):** Added `widgetKey` and `widgetLabel` in `overlay_config.ini` (500 ms hot-reloaded) to render live `Local\OpenMW_PluginState` values directly on the HUD.
- **SDK v5 Plugin Template & Repo Cleanup:** Updated `examples\CustomPluginTemplate.cpp` to demonstrate SDK v5 `EmitLuaEvent` + `RegisterCommandListener` + `SetSharedState`, and removed stray root artifact.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.28.0
- **SDK v5 Event Ring View (OpenMW_NativeMonitor.exe):** Added [4] Event Ring live stream view reading `Local\OpenMW_PluginEvent` (#seq | channel | payload table with [S]/[X] live filtering) alongside [1] Overview, [2] PluginState KV, and [3] Plugins & CmdBus.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.27.0
- **SDK v5 Structured C++ -> Lua Event Ring Buffer:** Added `api->EmitLuaEvent(channel, payload)` (16-entry `Local\OpenMW_PluginEvent` ring buffer) and `I.OpenMWNative.pollPluginEvents()` in OpenMW Lua so native plugins can push ordered discrete events without overwriting `SetSharedState` keys.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.26.0
- **Live PluginState & PluginCmd Inspector (OpenMW_NativeMonitor.exe):** Added 3 interactive CLI views ([1] Overview, [2] aligned Local\OpenMW_PluginState key-value table with [S]/[X] live filtering and byte-quota usage, [3] loaded OpenMW_Plugins\*.dll inventory + timestamped Local\OpenMW_PluginCmd history), [O] overlay toggle, and [P] interactive PLGCMD|<channel>|<payload> dispatcher.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.25.0 - 2026-12-10
- Polished OpenMW_NativeMonitor.exe with clean initial console clearing, automatic screen reset when output shrinks, and live openmw.exe process tracking to cleanly release and re-attach shared memory handles across OpenMW restarts.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.24.0 - 2026-12-10
- Upgraded OpenMW_NativeMonitor.exe to v1.24.0 to monitor Local\OpenMW_PluginState and Local\OpenMW_PluginCmd live traffic alongside Local\OpenMW_NativeBridge, added [C] clear and [Q] quit hotkeys, and integrated OpenMW_NativeMonitor.exe into build.ps1 compilation, SHA256SUMS.txt, release packaging, and local deployment.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.23.0 - 2026-12-10
- Added automatic overlay_config.ini mtime hot-reloading (polled every 500 ms with write-back loop suppression) in OpenMW_Overlay.dll so manual edits to hotkeys, theme, corner, or mini mode apply live in-game without restarting OpenMW.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.22.0 - 2026-12-10
- Upgraded C++ SDK to OPENMW_NATIVE_API_VERSION 4 (RegisterCommandListener and UnregisterCommandListener via Local\OpenMW_PluginCmd) and added I.OpenMWNative.sendPluginCommand(channel, payload) (ersion = 4) for full two-way Lua <-> C++ plugin messaging.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.21.0 - 2026-12-10
- Upgraded C++ SDK to OPENMW_NATIVE_API_VERSION 3 (ReadMemory, WriteMemory, and SetSharedState via Local\OpenMW_PluginState), added I.OpenMWNative.getPluginValue(key) to OpenMW_LuaBridge.dll and Lua scripts, and updated CustomPluginTemplate.cpp + API_REFERENCE.md.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.20.0 - 2026-12-10
- Hardened examples/build_example.ps1 with MinGW-w64/SDK header checks and -InstallDir support, and added an automated clean-room release ZIP build verification step to .github/workflows/build.yml.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.19.0 - 2026-12-10
- Added automated SDK symbol & changelog verification gates to uild.ps1 -Package (checking all OpenMWPluginAPI C++ members and I.OpenMWNative Lua methods against API_REFERENCE.md), expanded API_REFERENCE.md with full reference tables, and added examples/build_example.ps1 starter script.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.18.0 - 2026-12-10
- Synced `CHANGELOG.md` and `API_REFERENCE.md` through `v1.18.0` (covering `overlay_config.ini` hotkeys, `sdk/openmw_native_api.h`, `SHA256SUMS.txt` verification, and `build.ps1` flags) and upgraded `.github/workflows/build.yml` actions off Node.js 20.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.17.1 - 2026-12-10
- Added `-BumpVersion <X.Y.Z>` automation to `build.ps1` to update `src/version_info.rc`, `src/OpenMW_Overlay.cpp`, and `README.md` cleanly.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.16.1 - 2026-12-10
- Fixed newline escape in `build.ps1` for clean GitHub Actions CI execution.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.16.0 - 2026-12-10
- Added embedded Windows PE `FileVersion`/`ProductVersion` metadata via `src/version_info.rc` (`windres.exe`) and `-Package` ZIP release assembly in `build.ps1`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.15.1 - 2026-12-10
- Enforced `-Werror` alongside `-std=c++20 -Wall -Wextra` in `build.ps1` for zero-warning release builds.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.15.0 - 2026-12-10
- Resolved all `-Wall -Wextra` compiler warnings at source across `version.cpp`, `OpenMW_LuaBridge.cpp`, and `OpenMW_Overlay.cpp`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.14.0 - 2026-12-10
- Upgraded build pipeline to strict C++20 (`-std=c++20`), added `-Deploy` flag for simultaneous OpenMW + MO2 deployment, generated `dist/SHA256SUMS.txt`, and bundled `sdk/openmw_native_api.h` in release packages.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.13.1 - 2026-12-10
- Fixed default `VK_F7`–`VK_F10` (`0x76`–`0x79`) virtual-key initializers in `OpenMW_Overlay.cpp`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.13.0 - 2026-12-10
- Added customizable virtual-key hotkey remapping (`keyToggle`, `keyTheme`, `keyCorner`, `keyMini`) to `OpenMW_Plugins/overlay_config.ini`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.12.0 - 2026-12-10
- Added `F10` compact Mini-HUD toggle (`mini=0|1`) and live process RAM readout (`ramMB`) to `OpenMW_Overlay.dll`.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.11.1 - v1.11.3 - 2026-12-10
- Added GitHub release badge, `releases/latest` links, and HUD hotkey guide to `README.md`.
## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.8.0 - 2026-12-10
- Switched to HWND_TOPMOST UpdateLayeredWindow HUD (OpenMW_Overlay.dll) anchored to OpenMW's main window with live DWM (dwmapi.dll) FPS/frame-time telemetry, F7 toggle, and uild_and_test.ps1 automation.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.8.1 - 2026-12-10
- Vendored MinHook C sources cleanly, updated uild.ps1 to compile OpenMW_Overlay.dll, and updated README.md for 1.8.1.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.9.0 - 2026-12-10
- Added 60-sample live FPS sparkline graph and 1.5s peak-hold flick velocity marker to OpenMW_Overlay.dll.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.9.1 - 2026-12-10
- Replaced 	hird_party/minhook gitlink with vendored C sources, updated uild.ps1 to build all plugins including examples/OpenMW_NativeExt.cpp, and removed local uild_and_test.ps1 from repo root.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.9.3 - 2026-12-10
- Added exact OpenMW onFrame(dt) engine FPS reporting (engine_fps.txt with DWM fallback), 0-75 FPS sparkline scaling, F8 color theme cycling, and F9 corner snapping.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.9.4 - 2026-12-10
- Auto-hid overlay when OpenMW is unfocused (Alt+Tab) and re-asserted HWND_TOPMOST z-order on focus gain for Windows DWM borderless fullscreen.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.9.5 - 2026-12-10
- Switched F7/F8/F9 hotkeys to GetAsyncKeyState polling (bypassing SDL2 raw input capture) and matched foreground focus by GetWindowThreadProcessId so borderless fullscreen always displays the HUD.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.9.6 - 2026-12-10
- Restored reliable game != nullptr overlay visibility condition alongside GetAsyncKeyState F7/F8/F9 hotkeys and exact in-engine FPS telemetry.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.9.7 - 2026-12-10
- Assigned GWLP_HWNDPARENT owner to OpenMW's main HWND so Windows DWM composites the overlay above borderless fullscreen DirectFlip swapchains.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.9.8 - 2026-12-10
- Removed duplicate WH_KEYBOARD_LL hook so GetAsyncKeyState F7/F8/F9 polling toggles cleanly without double-triggering.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.9.9 - 2026-12-10
- Lowered FindOpenMWWindow() client size threshold from 1280x720 to 640x480 (with GetCurrentProcessId() check) so windowed 800x600 dev sessions display the overlay.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.9.10 - 2026-12-10
- Prevented ParseShared from overwriting F8 accent color themes with static default ovColor=40B4FF on every frame.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.10.0 - 2026-12-10
- Added persistent OpenMW_Plugins\overlay_config.ini saving/loading for F7 visibility, F8 accent color theme, and F9 screen corner placement.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.10.1 - 2026-12-10
- Upgraded .github/workflows/build.yml to package OpenMW_NativeLoader-win64.zip (with OpenMW_Plugins\, examples\, and lua_mod\) and automatically publish GitHub Releases on * tags.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.10.2 - 2026-12-10
- Deduplicated src/OpenMW_Overlay.cpp and merged examples\ + dist\examples\*.dll cleanly in .github/workflows/build.yml.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.11.0 - 2026-12-10
- Rewrote API_REFERENCE.md for 1.11.0 with complete OpenMW-Lua (I.OpenMWNative) quickstart examples, F7/F8/F9 HUD docs, and a step-by-step C++20 native plugin tutorial.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.11.1 - 2026-12-10
- Added Releases download badge, F7/F8/F9 hotkey guide, and API_REFERENCE link to README.md.

## v2.16.0
- Injected `SDL2!SDL_GL_SwapWindow` frame hook (`OpenMW_EngineHooks.dll`) for true per-frame `realFps`, `frameMs`, `frames`, and `targetFps` pacing.
- Injected `lua51!lua_pcall` hook with a lock-free 4-slot atomic cache to bind `_OpenMWNative_GetFps()` and `_OpenMWNative_Ping()` directly into OpenMW's live `lua_State*` VMs (`getDirectFps`, `pingDirectC`).
- Added primary-process guard in `OpenMW_LuaBridge.dll` to block windowless `<80 MB` helper processes from overwriting `native_state.txt`, and delta-throttled `PHYS_PLAYER` logging.
## v1.12.0 - 2026-12-10
- Added F10 compact Mini-HUD mode (268x28 single-line bar) and live process 
amMB readout to OpenMW_Overlay.dll, persisted in overlay_config.ini.
