param(
    [Parameter(Mandatory=$true)][string]$Name,
    [string]$OutDir = ".",
    [switch]$Compile,
    [string]$InstallDir = ""
)
$clean = ($Name -replace '[^A-Za-z0-9_]', '')
if (-not $clean) { Write-Error "Invalid plugin name."; exit 1 }
New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
$cppPath = Join-Path $OutDir "$clean.cpp"
$src = @"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstring>
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;

static void OnPluginCmd(const char* channel, const char* payload) {
    if (!g_api) return;
    int calls = (g_api->apiVersion >= 8 && g_api->IncrementPluginConfigInt)
        ? g_api->IncrementPluginConfigInt("$clean", "cmdCount", 1, 0) : 0;
    char reply[256]{};
    snprintf(reply, sizeof(reply), "$clean#%d:%s", calls, payload ? payload : "ok");
    if (g_api->Log) g_api->Log("[$clean] %s -> %s", channel ? channel : "", reply);
    if (g_api->apiVersion >= 3 && g_api->SetSharedState) g_api->SetSharedState("${clean}_lastReply", reply);
    if (g_api->apiVersion >= 5 && g_api->EmitLuaEvent) g_api->EmitLuaEvent("${clean}_event", reply);
}

static void NativeStatus(const char* arg, char* outBuf, size_t bufSize) {
    int calls = (g_api && g_api->apiVersion >= 7 && g_api->GetPluginConfigInt)
        ? g_api->GetPluginConfigInt("$clean", "cmdCount", 0) : 0;
    snprintf(outBuf, bufSize, "$clean ready (calls=%d, arg=%s)", calls, arg ? arg : "");
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api;
    if (!g_api || g_api->apiVersion < 14) return false;
    if (g_api->RegisterCommandListener) g_api->RegisterCommandListener("$clean", OnPluginCmd);
    if (g_api->RegisterNativeFunction) g_api->RegisterNativeFunction("${clean}_Status", NativeStatus);
    if (g_api->Log) g_api->Log("[$clean] Initialized on SDK v%u", g_api->apiVersion);
    return true;
}

extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    if (g_api && g_api->UnregisterCommandListener) g_api->UnregisterCommandListener("$clean");
    g_api = nullptr;
}
"@
Set-Content -Path $cppPath -Value $src -Encoding UTF8
Write-Host "Scaffolded $cppPath"
if ($Compile) {
    $exDir = Split-Path -Parent $MyInvocation.MyCommand.Path
    $absCpp = (Resolve-Path $cppPath).Path
    $absDll = Join-Path (Resolve-Path $OutDir).Path "$clean.dll"
    Push-Location $exDir
    try {
        & (Join-Path $exDir "build_example.ps1") -Source $absCpp -Out $absDll -InstallDir $InstallDir
        if ($LASTEXITCODE -ne 0) { exit 1 }
    } finally {
        Pop-Location
    }
}
