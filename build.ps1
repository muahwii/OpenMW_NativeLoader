param([switch]$Deploy, [switch]$Clean, [switch]$Package, [switch]$Test, [string]$BumpVersion)
if ($BumpVersion -match '^\d+\.\d+\.\d+$') {
    $c = $BumpVersion.Replace('.', ',')
    (Get-Content src\version_info.rc -Raw) -replace '\d+,\d+,\d+,0', "$c,0" -replace '\d+\.\d+\.\d+\.0', "$BumpVersion.0" | Set-Content src\version_info.rc -NoNewline
    (Get-Content src\OpenMW_Overlay.cpp -Raw) -replace 'v\d+\.\d+\.\d+', "v$BumpVersion" | Set-Content src\OpenMW_Overlay.cpp -NoNewline
    (Get-Content src\OpenMW_NativeMonitor.cpp -Raw) -replace 'v\d+\.\d+\.\d+', "v$BumpVersion" | Set-Content src\OpenMW_NativeMonitor.cpp -NoNewline
    (Get-Content README.md -Raw) -replace 'v\d+\.\d+\.\d+', "v$BumpVersion" | Set-Content README.md -NoNewline
    (Get-Content src\OpenMW_Overlay.cpp -Raw) -replace 'OpenMW_NativeLoader v\d+\.\d+\.\d+', "OpenMW_NativeLoader v$BumpVersion" | Set-Content src\OpenMW_Overlay.cpp -NoNewline
    (Get-Content API_REFERENCE.md -Raw) -replace 'v\d+\.\d+\.\d+', "v$BumpVersion" | Set-Content API_REFERENCE.md -NoNewline
    Write-Host "Bumped version to v$BumpVersion"
}
if ($Clean -and (Test-Path dist)) { Remove-Item dist -Recurse -Force }
New-Item -ItemType Directory -Path dist\examples -Force | Out-Null
$res = @(); if (Get-Command windres -ErrorAction SilentlyContinue) { & windres src\version_info.rc -O coff -o dist\version_info.res; if ($LASTEXITCODE -eq 0) { $res = @("dist\version_info.res") } }
$flags = @("-O2", "-shared", "-std=c++20", "-Wall", "-Wextra", "-Werror", "-Isrc", "-static-libgcc", "-static-libstdc++")
& x86_64-w64-mingw32-g++ @flags src\version.cpp src\version.def @res -o dist\version.dll; if ($LASTEXITCODE -ne 0) { exit 1 }
& x86_64-w64-mingw32-g++ @flags src\OpenMW_LuaBridge.cpp @res -o dist\OpenMW_LuaBridge.dll -lxinput -lwinmm; if ($LASTEXITCODE -ne 0) { exit 1 }
& x86_64-w64-mingw32-g++ @flags src\OpenMW_Overlay.cpp @res -o dist\OpenMW_Overlay.dll -lgdi32 -luser32 -ldwmapi; if ($LASTEXITCODE -ne 0) { exit 1 }
& x86_64-w64-mingw32-g++ @flags src\OpenMW_PhysicsEngine.cpp @res -o dist\OpenMW_PhysicsEngine.dll; if ($LASTEXITCODE -ne 0) { exit 1 }
& x86_64-w64-mingw32-g++ @flags src\OpenMW_MemoryLab.cpp @res -o dist\OpenMW_MemoryLab.dll; if ($LASTEXITCODE -ne 0) { exit 1 }
& x86_64-w64-mingw32-g++ @flags src\OpenMW_EngineHooks.cpp third_party\minhook\src\*.c third_party\minhook\src\hde\*.c -Ithird_party\minhook\include @res -o dist\OpenMW_EngineHooks.dll -lopengl32 -lwinmm; if ($LASTEXITCODE -ne 0) { exit 1 }
& x86_64-w64-mingw32-g++ -O2 -std=c++20 -Wall -Wextra -Werror -Isrc -static-libgcc -static-libstdc++ src\OpenMW_NativeMonitor.cpp @res -o dist\OpenMW_NativeMonitor.exe; if ($LASTEXITCODE -ne 0) { exit 1 }
& x86_64-w64-mingw32-g++ -O2 -std=c++20 -Wall -Wextra -Werror -mwindows -Isrc -static-libgcc -static-libstdc++ src\CSSE_Installer.cpp @res -o dist\CSSE_Installer.exe -lole32 -luuid -lshell32 -lcomdlg32; if ($LASTEXITCODE -ne 0) { exit 1 }
if (Test-Path "examples\OpenMW_NativeExt.cpp") {
    & x86_64-w64-mingw32-g++ @flags examples\OpenMW_NativeExt.cpp third_party\minhook\src\*.c third_party\minhook\src\hde\*.c -Ithird_party\minhook\include -o dist\examples\OpenMW_NativeExt.dll; if ($LASTEXITCODE -ne 0) { exit 1 }
}
if (Test-Path "examples\CustomPluginTemplate.cpp") {
    & x86_64-w64-mingw32-g++ @flags examples\CustomPluginTemplate.cpp -o dist\examples\CustomPluginTemplate.dll; if ($LASTEXITCODE -ne 0) { exit 1 }
}
Get-ChildItem dist -Recurse -Include *.dll,*.exe | ForEach-Object { $h=(Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower(); "$h  $($_.Name) ($($_.Length) B)" } | Tee-Object -FilePath dist\SHA256SUMS.txt
if ($Test) {
    $abiSrc = @"
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <windows.h>
#include "openmw_native_api.h"
static_assert(OPENMW_NATIVE_API_VERSION == 20, "Expected SDK v20");
static_assert(offsetof(OpenMWPluginAPI, QueueMainThreadTask) > offsetof(OpenMWPluginAPI, ExecuteConsoleCommand), "ABI layout");
struct DummyV { virtual ~DummyV() = default; virtual int Calc(int x) { return x + 10; } };
using CalcFn = int(*)(DummyV*, int);
static CalcFn g_origCalc = nullptr;
static int DetourCalc(DummyV* s, int x) { return (g_origCalc ? g_origCalc(s, x) : 0) * 2; }
int main() {
    OpenMWPluginAPI api{}; api.apiVersion = OPENMW_NATIVE_API_VERSION;
    if (api.apiVersion != 20) return 1;
    DummyV obj; DummyV* volatile p = &obj;
    if (p->Calc(5) != 15) return 2;
    void** vt = *reinterpret_cast<void***>(&obj);
    DWORD oldP = 0, tmp = 0;
    if (!VirtualProtect(&vt[2], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldP)) return 3;
    g_origCalc = reinterpret_cast<CalcFn>(vt[2]); vt[2] = reinterpret_cast<void*>(&DetourCalc);
    VirtualProtect(&vt[2], sizeof(void*), oldP, &tmp);
    if (p->Calc(5) != 30) return 4;
    VirtualProtect(&vt[2], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldP);
    vt[2] = reinterpret_cast<void*>(g_origCalc);
    VirtualProtect(&vt[2], sizeof(void*), oldP, &tmp);
    return (p->Calc(5) == 15) ? 0 : 5;
}
"@
    Set-Content "dist\_abi_test.cpp" $abiSrc -Encoding UTF8
    & x86_64-w64-mingw32-g++ -O2 -std=c++20 -Wall -Wextra -Werror -Isrc -static-libgcc -static-libstdc++ dist\_abi_test.cpp -o dist\_abi_test.exe; if ($LASTEXITCODE -ne 0) { exit 1 }
    & .\dist\_abi_test.exe; if ($LASTEXITCODE -ne 0) { exit 1 }
    Remove-Item dist\_abi_test.cpp, dist\_abi_test.exe -Force
    & .\examples\new_plugin.ps1 -Name _SmokePlugin -OutDir dist -Compile; if ($LASTEXITCODE -ne 0) { exit 1 }
    Remove-Item dist\_SmokePlugin.cpp, dist\_SmokePlugin.dll -Force
    Write-Host "Passed SDK v20 C++20 ABI & plugin scaffolder verification!"
}
if ($Package) {
    $ver = if ((Get-Content README.md -Raw) -match 'v(\d+\.\d+\.\d+)') { $Matches[1] } else { "" }
    $apiDoc = Get-Content API_REFERENCE.md -Raw
    $chgDoc = Get-Content CHANGELOG.md -Raw
    if ($ver -and ($chgDoc -notmatch "(?m)^## v$([regex]::Escape($ver))\b")) { Write-Error "CHANGELOG.md is missing an entry for v$ver"; exit 1 }
    if ($ver -and ($apiDoc -notmatch "\bv$([regex]::Escape($ver))\b")) { Write-Error "API_REFERENCE.md version does not match v$ver"; exit 1 }
    $cppSyms = [regex]::Matches((Get-Content src\openmw_native_api.h -Raw), '(?:\(\*|\b)([A-Za-z_]\w*)\s*(?:\)|;)') | ForEach-Object { $_.Groups[1].Value } | Where-Object { $_ -notin @('uint32_t','uintptr_t','size_t','void','bool','const','char','fmt','pattern','targetAddr','detourFn','outTrampoline','stealBytes','trampoline','OpenMWPluginAPI','OpenMWPluginInitFn','OpenMWPluginShutdownFn','api','pluginName','key','defaultVal','outBuf','bufSize','value','delta','index','idaPattern','fn','rva','sig','args','outRet','uint64_t','taskId','funcName','arg','CSSEMessageType','CSSE_MSG_POST_LOAD','CSSE_MSG_SAVE_GAME','CSSE_MSG_LOAD_GAME','CSSE_MSG_DATA_LOADED','CSSE_MSG_USER','CSSEMessage','sender','type','data','dataLen','CSSEGameEvent','eventName','sourceId','targetId','extra','value','CSSEMessageCallback','CSSEGameEventCallback','pluginName','callback','targetPlugin','interfaceName','ifacePtr','CSSEPluginInfo','infoVersion','name','author','version','minSdkVersion','requiredPlugins','CSSEConsoleCmdCallback','OpenMWPluginQueryFn','outInfo','cmdName','helpText','cmdLine','outReply','replySize','ev','msg','CSSEPlayerSnapshot','health','maxHealth','magicka','maxMagicka','fatigue','maxFatigue','gameHour','isExterior','cellName','equippedWeapon','CSSEMainThreadTaskFn','outSnap','actorId','vitalName','delta','recordId','count','casterId','spellId','targetId','weatherId','scale','taskFn','userData') } | Select-Object -Unique
    $luaBlock = if ((Get-Content lua_mod\OpenMW_NativeBridge\scripts\OpenMW_NativeBridge\player.lua -Raw) -match '(?s)local api = \{(.*?)\n\}') { $Matches[1] } else { "" }
    $luaSyms = [regex]::Matches($luaBlock, '(?m)^\s{4}([A-Za-z_]\w*)\s*=') | ForEach-Object { $_.Groups[1].Value } | Select-Object -Unique
    $missing = @($cppSyms + $luaSyms | Where-Object { $apiDoc -notmatch "\b$([regex]::Escape($_))\b" })
    if ($missing.Count -gt 0) { Write-Error "API_REFERENCE.md is missing symbols: $($missing -join ', ')"; exit 1 }
    Write-Host "Verified docs & changelog for v$ver ($($cppSyms.Count) C++ symbols, $($luaSyms.Count) Lua symbols)"
    if (Test-Path dist\pkg) { Remove-Item dist\pkg -Recurse -Force }
    New-Item -ItemType Directory -Path dist\pkg\OpenMW_Plugins, dist\pkg\sdk, dist\pkg\examples -Force | Out-Null
    Copy-Item dist\version.dll, dist\OpenMW_NativeMonitor.exe, dist\CSSE_Installer.exe, dist\SHA256SUMS.txt, README.md, API_REFERENCE.md, COMPATIBILITY.md, CHANGELOG.md, LICENSE dist\pkg\
    if (Test-Path dist\sdk_pkg) { Remove-Item dist\sdk_pkg -Recurse -Force }; New-Item -ItemType Directory -Path dist\sdk_pkg\include, dist\sdk_pkg\examples, dist\sdk_pkg\templates, dist\sdk_pkg\docs, dist\sdk_pkg\tests -Force | Out-Null; Copy-Item src\openmw_native_api.h, src\csse_common.h dist\sdk_pkg\include\; Copy-Item examples\CustomPluginTemplate.cpp, examples\sample_plugin.cssepkg.json dist\sdk_pkg\examples\; Copy-Item examples\CustomPluginTemplate.cpp dist\sdk_pkg\templates\CSSEPluginTemplate.cpp; Copy-Item examples\new_plugin.ps1, examples\build_example.ps1, examples\build_sdk_plugin.ps1 dist\sdk_pkg\templates\; Copy-Item examples\QUICKSTART_SDK.md dist\sdk_pkg\docs\; Copy-Item API_REFERENCE.md, COMPATIBILITY.md, CHANGELOG.md, LICENSE dist\sdk_pkg\docs\; "CSSE SDK v20 (OpenMW_NativeLoader v$ver)" | Set-Content dist\sdk_pkg\SDK_VERSION.txt -Encoding UTF8; Compress-Archive -Path dist\sdk_pkg\* -DestinationPath dist\CSSE_SDK-win64.zip -Force
    Copy-Item src\openmw_native_api.h dist\pkg\sdk\
    Copy-Item dist\OpenMW_LuaBridge.dll, dist\OpenMW_Overlay.dll, dist\OpenMW_PhysicsEngine.dll, dist\OpenMW_MemoryLab.dll, dist\OpenMW_EngineHooks.dll dist\pkg\OpenMW_Plugins\
    Copy-Item lua_mod dist\pkg\ -Recurse
    Copy-Item examples\* dist\pkg\examples\ -Recurse
    if (Test-Path dist\examples\*.dll) { Copy-Item dist\examples\*.dll dist\pkg\examples\ }
    Compress-Archive -Path dist\pkg\* -DestinationPath dist\OpenMW_NativeLoader-win64.zip -Force
    Write-Host "Packaged dist\OpenMW_NativeLoader-win64.zip"
}
if ($Deploy) {
    foreach ($root in @("C:\OpenMW 0.51.0")) {
        if (Test-Path $root) {
            New-Item -ItemType Directory -Path "$root\OpenMW_Plugins" -Force | Out-Null
            Copy-Item dist\version.dll, dist\OpenMW_NativeMonitor.exe "$root\" -Force
            Copy-Item dist\OpenMW_LuaBridge.dll, dist\OpenMW_Overlay.dll, dist\OpenMW_PhysicsEngine.dll, dist\OpenMW_MemoryLab.dll, dist\OpenMW_EngineHooks.dll, dist\examples\CustomPluginTemplate.dll "$root\OpenMW_Plugins\" -Force
            Write-Host "Deployed native binaries to $root"
        }
    }
    $mo2Bridge = "C:\Morrowind Remastered\mods\OpenMW_NativeBridge"
    if (Test-Path "C:\Morrowind Remastered\mods") {
        New-Item -ItemType Directory -Path $mo2Bridge -Force | Out-Null
        Copy-Item "lua_mod\OpenMW_NativeBridge\*" $mo2Bridge -Recurse -Force
        Write-Host "Deployed OpenMW_NativeBridge Lua mod to $mo2Bridge"
    }
}
Write-Host "Built all targets cleanly into dist\!"

$chitExe = "$HOME\OneDrive\Desktop\ChitScript\dist\chitlang.exe"
if (Test-Path $chitExe) {
    Get-ChildItem -Path "$PSScriptRoot\lua_mod" -Filter "*.chit" -ErrorAction SilentlyContinue | ForEach-Object {
        & $chitExe build $_.FullName "C:\Morrowind Remastered\mods"
    }
}
