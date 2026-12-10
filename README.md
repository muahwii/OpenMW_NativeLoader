# OpenMW_NativeLoader (v1.11.2)

[![Latest Release](https://shields.io)](https://github.com)

Native x64 plugin loader (`version.dll` proxy), OpenMW-Lua bridge, and transparent overlay HUD for OpenMW on Windows.

## In-Game Overlay Controls (`OpenMW_Overlay.dll`)
- **`F7`**: Toggle overlay visibility.
- **`F8`**: Cycle through 5 accent themes.
- **`F9`**: Snap HUD across 4 screen corners.
- Settings save automatically to `OpenMW_Plugins\overlay_config.ini`.

## Quick Install
1. Download `OpenMW_NativeLoader-win64.zip` from [GitHub Releases](https://github.com) (or build via `.\build.ps1`).
2. Place `version.dll` next to `openmw.exe` and copy `OpenMW_Plugins\` into your OpenMW folder.
3. Enable `lua_mod\OpenMW_NativeBridge` in Mod Organizer 2.
4. See [API_REFERENCE.md](API_REFERENCE.md) to write Lua or C++ plugins.
