#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;

static void OnCustomPing(const char* channel, const char* payload) {
    if (!g_api) return;
    if (g_api->Log) g_api->Log("[CustomPlugin] Received '%s': %s", channel, payload ? payload : "");
    int pings = (g_api->apiVersion >= 8 && g_api->IncrementPluginConfigInt) ? g_api->IncrementPluginConfigInt("CustomPluginTemplate", "pingCount", 1, 0) : 0;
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

static void OnCellChanged(const char*, const char* payload) {
    if (!g_api) return;
    int cells = (g_api->apiVersion >= 8 && g_api->IncrementPluginConfigInt) ? g_api->IncrementPluginConfigInt("CustomPluginTemplate", "cellsVisited", 1, 0) : 0;
    char num[32]{}; snprintf(num, sizeof(num), "%d", cells);
    if (g_api->SetSharedState) {
        g_api->SetSharedState("customPluginCells", num);
        g_api->SetSharedState("customPluginLastCell", payload ? payload : "");
    }
}

static void OnCombatHit(const char*, const char* payload) {
    if (!g_api) return;
    int hits = (g_api->apiVersion >= 8 && g_api->IncrementPluginConfigInt) ? g_api->IncrementPluginConfigInt("CustomPluginTemplate", "combatHits", 1, 0) : 0;
    char num[32]{}; snprintf(num, sizeof(num), "%d", hits);
    if (g_api->SetSharedState) g_api->SetSharedState("customPluginHits", num);
    if (g_api->EmitLuaEvent) g_api->EmitLuaEvent("combat_ack", payload ? payload : num);
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api;
    if (!g_api || g_api->apiVersion < 8) return false;
    int sessions = g_api->IncrementPluginConfigInt ? g_api->IncrementPluginConfigInt("CustomPluginTemplate", "sessionCount", 1, 0) : 1;
    int pings = g_api->GetPluginConfigInt ? g_api->GetPluginConfigInt("CustomPluginTemplate", "pingCount", 0) : 0;
    int cells = g_api->GetPluginConfigInt ? g_api->GetPluginConfigInt("CustomPluginTemplate", "cellsVisited", 0) : 0;
    int hits = g_api->GetPluginConfigInt ? g_api->GetPluginConfigInt("CustomPluginTemplate", "combatHits", 0) : 0;
    if (g_api->Log) g_api->Log("[CustomPlugin] Initialized SDK v%u (sessions=%d, pings=%d, cells=%d, hits=%d)", g_api->apiVersion, sessions, pings, cells, hits);
    char sBuf[32]{}, pBuf[32]{}, cBuf[32]{}, hBuf[32]{};
    snprintf(sBuf, sizeof(sBuf), "%d", sessions);
    snprintf(pBuf, sizeof(pBuf), "%d", pings);
    snprintf(cBuf, sizeof(cBuf), "%d", cells);
    snprintf(hBuf, sizeof(hBuf), "%d", hits);
    if (g_api->SetSharedState) {
        g_api->SetSharedState("customPluginActive", "1");
        g_api->SetSharedState("customPluginSessions", sBuf);
        g_api->SetSharedState("customPluginPings", pBuf);
        g_api->SetSharedState("customPluginCells", cBuf);
        g_api->SetSharedState("customPluginHits", hBuf);
    }
    if (g_api->RegisterCommandListener) {
        g_api->RegisterCommandListener("custom_ping", &OnCustomPing);
        g_api->RegisterCommandListener("cell_changed", &OnCellChanged);
        g_api->RegisterCommandListener("combat_hit", &OnCombatHit);
    }
    if (g_api->EmitLuaEvent) g_api->EmitLuaEvent("custom_ready", "sdk_v8_online");
    return true;
}

extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    if (g_api && g_api->UnregisterCommandListener) {
        g_api->UnregisterCommandListener("custom_ping");
        g_api->UnregisterCommandListener("cell_changed");
        g_api->UnregisterCommandListener("combat_hit");
    }
    if (g_api && g_api->SetSharedState) {
        g_api->SetSharedState("customPluginActive", "");
        g_api->SetSharedState("customPluginSessions", "");
        g_api->SetSharedState("customPluginPings", "");
        g_api->SetSharedState("customPluginCells", "");
        g_api->SetSharedState("customPluginHits", "");
        g_api->SetSharedState("customPluginLastCell", "");
        g_api->SetSharedState("customPluginLastReply", "");
    }
    if (g_api && g_api->Log) g_api->Log("[CustomPlugin] Unloaded cleanly.");
}
