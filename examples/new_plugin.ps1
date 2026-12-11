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
#include "csse_common.h"

struct ${clean}State {
    uint32_t hitsObserved;
    double totalDamage;
};

static ${clean}State g_state{};

static void OnCsseMessage(const CSSEMessage* msg) {
    if (!msg || !csse::Runtime::Api()) return;
    if (msg->type == CSSE_MSG_POST_LOAD) {
        csse::Runtime::Api()->Log("[$clean] Received CSSE_MSG_POST_LOAD from %s", msg->sender ? msg->sender : "CSSE");
    } else if (msg->type == CSSE_MSG_SAVE_GAME) {
        csse::CoSave::WriteStruct("slot_auto", "CSSE", g_state);
    } else if (msg->type == CSSE_MSG_LOAD_GAME) {
        csse::CoSave::ReadStruct("slot_auto", "CSSE", g_state);
    }
}

static void OnActorHitEvent(const CSSEGameEvent* ev) {
    if (!ev) return;
    g_state.hitsObserved++;
    g_state.totalDamage += ev->value;
}

static void OnPluginCmd(const char* channel, const char* payload) {
    const auto* api = csse::Runtime::Api();
    if (!api) return;
    csse::Config cfg("$clean");
    int calls = cfg.Increment("cmdCount", 1, 0);
    char reply[256]{};
    snprintf(reply, sizeof(reply), "$clean#%d:%s (hits=%u)", calls, payload ? payload : "ok", g_state.hitsObserved);
    if (api->Log) api->Log("[$clean] %s -> %s", channel ? channel : "", reply);
    if (api->SetSharedState) api->SetSharedState("${clean}_lastReply", reply);
    if (api->EmitLuaEvent) api->EmitLuaEvent("${clean}_event", reply);
}

static void NativeStatus(const char* arg, char* outBuf, size_t bufSize) {
    csse::Config cfg("$clean");
    int calls = cfg.GetInt("cmdCount", 0);
    snprintf(outBuf, bufSize, "$clean ready (calls=%d, hits=%u, dmg=%.1f, arg=%s)",
             calls, g_state.hitsObserved, g_state.totalDamage, arg ? arg : "");
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Query(const OpenMWPluginAPI* api, CSSEPluginInfo* outInfo) {
    (void)api;
    if (!outInfo) return false;
    outInfo->infoVersion = 1;
    outInfo->name = "$clean";
    outInfo->author = "CSSE Developer";
    outInfo->version = "1.0.0";
    outInfo->minSdkVersion = 19;
    outInfo->requiredPlugins = "";
    return true;
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    if (!csse::Runtime::Bind(api, 19)) return false;
    api->RegisterCommandListener("$clean", OnPluginCmd);
    api->RegisterNativeFunction("${clean}_Status", NativeStatus);
    csse::Runtime::OnMessage("$clean", OnCsseMessage);
    csse::Runtime::OnGameEvent("OnActorHit", OnActorHitEvent);
    csse::Runtime::ExposeInterface("CSSE.$clean.v1", &g_state);
    if (api->Log) api->Log("[$clean] Initialized on CSSE SDK v%u", api->apiVersion);
    return true;
}

extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    if (const auto* api = csse::Runtime::Api(); api && api->UnregisterCommandListener) {
        api->UnregisterCommandListener("$clean");
    }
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