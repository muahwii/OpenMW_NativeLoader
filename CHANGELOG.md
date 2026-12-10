
## v1.8.0 - 2026-12-10
- Switched to HWND_TOPMOST UpdateLayeredWindow HUD (OpenMW_Overlay.dll) anchored to OpenMW's main window with live DWM (dwmapi.dll) FPS/frame-time telemetry, F7 toggle, and uild_and_test.ps1 automation.

## v1.8.1 - 2026-12-10
- Vendored MinHook C sources cleanly, updated uild.ps1 to compile OpenMW_Overlay.dll, and updated README.md for 1.8.1.

## v1.9.0 - 2026-12-10
- Added 60-sample live FPS sparkline graph and 1.5s peak-hold flick velocity marker to OpenMW_Overlay.dll.

## v1.9.1 - 2026-12-10
- Replaced 	hird_party/minhook gitlink with vendored C sources, updated uild.ps1 to build all plugins including examples/OpenMW_NativeExt.cpp, and removed local uild_and_test.ps1 from repo root.

## v1.9.3 - 2026-12-10
- Added exact OpenMW onFrame(dt) engine FPS reporting (engine_fps.txt with DWM fallback), 0-75 FPS sparkline scaling, F8 color theme cycling, and F9 corner snapping.

## v1.9.4 - 2026-12-10
- Auto-hid overlay when OpenMW is unfocused (Alt+Tab) and re-asserted HWND_TOPMOST z-order on focus gain for Windows DWM borderless fullscreen.

## v1.9.5 - 2026-12-10
- Switched F7/F8/F9 hotkeys to GetAsyncKeyState polling (bypassing SDL2 raw input capture) and matched foreground focus by GetWindowThreadProcessId so borderless fullscreen always displays the HUD.

## v1.9.6 - 2026-12-10
- Restored reliable game != nullptr overlay visibility condition alongside GetAsyncKeyState F7/F8/F9 hotkeys and exact in-engine FPS telemetry.

## v1.9.7 - 2026-12-10
- Assigned GWLP_HWNDPARENT owner to OpenMW's main HWND so Windows DWM composites the overlay above borderless fullscreen DirectFlip swapchains.

## v1.9.8 - 2026-12-10
- Removed duplicate WH_KEYBOARD_LL hook so GetAsyncKeyState F7/F8/F9 polling toggles cleanly without double-triggering.

## v1.9.9 - 2026-12-10
- Lowered FindOpenMWWindow() client size threshold from 1280x720 to 640x480 (with GetCurrentProcessId() check) so windowed 800x600 dev sessions display the overlay.

## v1.9.10 - 2026-12-10
- Prevented ParseShared from overwriting F8 accent color themes with static default ovColor=40B4FF on every frame.

## v1.10.0 - 2026-12-10
- Added persistent OpenMW_Plugins\overlay_config.ini saving/loading for F7 visibility, F8 accent color theme, and F9 screen corner placement.

## v1.10.1 - 2026-12-10
- Upgraded .github/workflows/build.yml to package OpenMW_NativeLoader-win64.zip (with OpenMW_Plugins\, examples\, and lua_mod\) and automatically publish GitHub Releases on * tags.

## v1.10.2 - 2026-12-10
- Deduplicated src/OpenMW_Overlay.cpp and merged examples\ + dist\examples\*.dll cleanly in .github/workflows/build.yml.

## v1.11.0 - 2026-12-10
- Rewrote API_REFERENCE.md for 1.11.0 with complete OpenMW-Lua (I.OpenMWNative) quickstart examples, F7/F8/F9 HUD docs, and a step-by-step C++20 native plugin tutorial.

## v1.11.1 - 2026-12-10
- Added Releases download badge, F7/F8/F9 hotkey guide, and API_REFERENCE link to README.md.

## v1.12.0 - 2026-12-10
- Added F10 compact Mini-HUD mode (268x28 single-line bar) and live process amMB readout to OpenMW_Overlay.dll, persisted in overlay_config.ini.
