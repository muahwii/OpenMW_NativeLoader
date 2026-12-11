# CSSE Standalone Developer SDK Quickstart (SDK v20)

1. Extract `CSSE_SDK-win64.zip` anywhere on disk (no full OpenMW_NativeLoader repo needed).
2. Copy `templates\CSSEPluginTemplate.cpp` to `MyPlugin.cpp`.
3. Compile with `templates\build_sdk_plugin.ps1`:
   `.\templates\build_sdk_plugin.ps1 -Source .\MyPlugin.cpp -Out .\MyPlugin.dll`
4. Drop `MyPlugin.dll` and a `.cssepkg.json` manifest into `<OpenMW>\OpenMW_Plugins\`.
