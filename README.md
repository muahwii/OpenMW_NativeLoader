# OpenMW_NativeLoader (Work in Progress)

> **⚠️ Work in Progress (`v0.4-wip`):** Active development build. APIs, IPC transport, and plugin headers are subject to change.

An SKSE-style C++ native plugin loader (`version.dll` proxy) and two-way OpenMW-Lua <-> C++ bridge for **OpenMW (Windows x64)**.

## Current Status
- [x] Zero-patch `version.dll` proxy loader for `openmw.exe`
- [x] Plugin SDK (`openmw_native_api.h`) with `exeBase`, `exeSize`, logging, and wildcard AoB pattern scanning
- [x] Two-way OpenMW-Lua <-> C++ bridge (`OpenMW_LuaBridge.dll` + `OpenMW_NativeBridge.omwscripts`)
- [x] Lua `I.OpenMWNative` interface (`rumble`, `beep`, `flashWindow`, `getClipboard`, `setClipboard`, safe memory reads, AoB scans)
- [ ] Direct shared-memory ring buffer transport (replacing log-tail IPC)
- [x] Hot-reloadable C++ sub-DLL lifecycle (`FreeLibrary` / reload without restarting OpenMW)

## Building from Source (Windows x64)
Requires **MinGW-w64 (`x86_64-w64-mingw32-g++`)** on your Windows `PATH`:
```powershell
.\build.ps1
```

## Installation
1. Copy `dist\version.dll` next to `openmw.exe`.
2. Create an `OpenMW_Plugins\` folder next to `openmw.exe` and copy `dist\OpenMW_LuaBridge.dll` into it.
3. Install `lua_mod\OpenMW_NativeBridge` in Mod Organizer 2 (or add its `data=` path and `content=OpenMW_NativeBridge.omwscripts` to `openmw.cfg`) near the top of your load order.

## Author
Created by **muahwii**.