# CSSE Compatibility Matrix & Safety Guarantees (v2.23.0 / SDK v20)

| Component | Compatibility Requirement | Enforcement Mechanism |
| :--- | :--- | :--- |
| **CSSE Core (version.dll)** | OpenMW 0.48 - 0.51+ (Windows x64 AMD64) | PE64 header check in CSSE_Installer.exe + x64 VEH Crash-Guard |
| **Native C++20 Plugins** | Declared minSdkVersion <= 20 & loaded requiredPlugins | Pre-init OpenMWPlugin_Query + .cssepkg.json manifest check |
| **LuaJIT 5.1 C-VM Bridge (csse.*)** | lua51.dll (lua_pcall, lua_createtable, lua_pushcclosure) | Dynamic symbol resolution in OpenMW_EngineHooks.dll |
| **ChitLang Integration** | ChitScript v7.9.0+ (import csse / cpp_native) | Compile-time validation + runtime type(_OpenMWNative_*) guards |
| **Co-Save Serialization (.chitcosave)** | Magic header CHITCSV1 + 4-char FourCC + atomic swap | MoveFileExA(..., MOVEFILE_REPLACE_EXISTING) + 1 MB bound |
| **Low-Level VTable & AOB Hooks** | Validated engine signatures & committed readable pages | VirtualQuery readability guard + allowlisted RVA enforcement |
