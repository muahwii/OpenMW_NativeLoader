#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;

static void OnCustomPing(const char* channel, const char* payload) {
    if (!g_api) return;
    if (g_api->Log) g_api->Log("[CustomPlugin] Received '%s': %s", channel, payload ? payload : "");
    char reply[256]{};
    snprintf(reply, sizeof(reply), "pong:%s", payload ? payload : "ok");
    if (g_api->apiVersion >= 3 && g_api->SetSharedState) {
        g_api->SetSharedState("customPluginLastReply", reply);
    }
    if (g_api->apiVersion >= 5 && g_api->EmitLuaEvent) {
        g_api->EmitLuaEvent("custom_pong", reply);
    }
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api;
    if (!g_api || g_api->apiVersion < 5) return false;
    if (g_api->Log) g_api->Log("[CustomPlugin] Initialized (SDK v%u, Base=0x%llX)", g_api->apiVersion, (unsigned long long)g_api->exeBase);
    if (g_api->SetSharedState) g_api->SetSharedState("customPluginActive", "1");
    if (g_api->RegisterCommandListener) g_api->RegisterCommandListener("custom_ping", &OnCustomPing);
    if (g_api->EmitLuaEvent) g_api->EmitLuaEvent("custom_ready", "sdk_v5_online");
    return true;
}

extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    if (g_api && g_api->UnregisterCommandListener) g_api->UnregisterCommandListener("custom_ping");
    if (g_api && g_api->SetSharedState) {
        g_api->SetSharedState("customPluginActive", "");
        g_api->SetSharedState("customPluginLastReply", "");
    }
    if (g_api && g_api->Log) g_api->Log("[CustomPlugin] Unloaded cleanly.");
}
