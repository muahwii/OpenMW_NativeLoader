#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;

static void OnCustomPing(const char* channel, const char* payload) {
    if (!g_api) return;
    if (g_api->Log) g_api->Log("[CustomPlugin] Received '%s': %s", channel, payload ? payload : "");
    int pings = 0;
    if (g_api->apiVersion >= 8 && g_api->IncrementPluginConfigInt) {
        pings = g_api->IncrementPluginConfigInt("CustomPluginTemplate", "pingCount", 1, 0);
    }
    char num[32]{}, reply[256]{};
    snprintf(num, sizeof(num), "%d", pings);
    snprintf(reply, sizeof(reply), "pong#%d:%s", pings, payload ? payload : "ok");
    if (g_api->apiVersion >= 3 && g_api->SetSharedState) {
        g_api->SetSharedState("customPluginPings", num);
        g_api->SetSharedState("customPluginLastReply", reply);
    }
    if (g_api->apiVersion >= 5 && g_api->EmitLuaEvent) {
        g_api->EmitLuaEvent("custom_pong", reply);
    }
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api;
    if (!g_api || g_api->apiVersion < 8) return false;
    int sessions = g_api->IncrementPluginConfigInt ? g_api->IncrementPluginConfigInt("CustomPluginTemplate", "sessionCount", 1, 0) : 1;
    int pings = g_api->GetPluginConfigInt ? g_api->GetPluginConfigInt("CustomPluginTemplate", "pingCount", 0) : 0;
    if (g_api->Log) g_api->Log("[CustomPlugin] Initialized SDK v%u (sessions=%d, pings=%d, Base=0x%llX)", g_api->apiVersion, sessions, pings, (unsigned long long)g_api->exeBase);
    char sBuf[32]{}, pBuf[32]{};
    snprintf(sBuf, sizeof(sBuf), "%d", sessions);
    snprintf(pBuf, sizeof(pBuf), "%d", pings);
    if (g_api->SetSharedState) {
        g_api->SetSharedState("customPluginActive", "1");
        g_api->SetSharedState("customPluginSessions", sBuf);
        g_api->SetSharedState("customPluginPings", pBuf);
    }
    if (g_api->RegisterCommandListener) g_api->RegisterCommandListener("custom_ping", &OnCustomPing);
    if (g_api->EmitLuaEvent) g_api->EmitLuaEvent("custom_ready", "sdk_v8_online");
    return true;
}

extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    if (g_api && g_api->UnregisterCommandListener) g_api->UnregisterCommandListener("custom_ping");
    if (g_api && g_api->SetSharedState) {
        g_api->SetSharedState("customPluginActive", "");
        g_api->SetSharedState("customPluginSessions", "");
        g_api->SetSharedState("customPluginPings", "");
        g_api->SetSharedState("customPluginLastReply", "");
    }
    if (g_api && g_api->Log) g_api->Log("[CustomPlugin] Unloaded cleanly.");
}
