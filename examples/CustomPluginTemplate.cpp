#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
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
    if (g_api->apiVersion >= 5 && g_api->EmitLuaEvent) g_api->EmitLuaEvent("custom_pong", reply);
}

static void OnCellChanged(const char*, const char* payload) {
    if (!g_api) return;
    int cells = (g_api->apiVersion >= 8 && g_api->IncrementPluginConfigInt) ? g_api->IncrementPluginConfigInt("CustomPluginTemplate", "cellsVisited", 1, 0) : 0;
    char num[32]{}; snprintf(num, sizeof(num), "%d", cells);
    if (g_api->SetSharedState) {
        g_api->SetSharedState("customPluginCells", num);
        g_api->SetSharedState("customPluginLastCell", payload ? payload : "");
    }
    if (cells >= 10 && g_api->GetPluginConfigInt && g_api->SetPluginConfigInt && g_api->GetPluginConfigInt("CustomPluginTemplate", "ach_explorer", 0) == 0) {
        g_api->SetPluginConfigInt("CustomPluginTemplate", "ach_explorer", 1);
        if (g_api->EmitLuaEvent) g_api->EmitLuaEvent("achievement_unlocked", "EXPLORER (10 Cells Visited)");
    }
}

static void OnCombatHit(const char*, const char* payload) {
    if (!g_api) return;
    int dmgInt = 0, lethal = 0;
    if (payload) {
        dmgInt = (int)(atof(payload) + 0.5);
        if (const char* bar = strchr(payload, '|')) lethal = atoi(bar + 1);
    }
    int hits = g_api->IncrementPluginConfigInt ? g_api->IncrementPluginConfigInt("CustomPluginTemplate", "combatHits", 1, 0) : 0;
    int totDmg = (dmgInt > 0 && g_api->IncrementPluginConfigInt) ? g_api->IncrementPluginConfigInt("CustomPluginTemplate", "totalDamage", dmgInt, 0) : 0;
    int prevBest = g_api->GetPluginConfigInt ? g_api->GetPluginConfigInt("CustomPluginTemplate", "bestHit", 0) : 0;
    int kills = g_api->GetPluginConfigInt ? g_api->GetPluginConfigInt("CustomPluginTemplate", "killCount", 0) : 0;
    if (lethal > 0 && g_api->IncrementPluginConfigInt) kills = g_api->IncrementPluginConfigInt("CustomPluginTemplate", "killCount", 1, 0);
    if (dmgInt > prevBest && g_api->SetPluginConfigInt) {
        g_api->SetPluginConfigInt("CustomPluginTemplate", "bestHit", dmgInt);
        if (g_api->EmitLuaEvent) { char m[96]{}; snprintf(m, sizeof(m), "NEW RECORD HIT: %d DMG!", dmgInt); g_api->EmitLuaEvent("milestone_reached", m); }
    } else if (lethal > 0 && kills > 0 && (kills % 5) == 0 && g_api->EmitLuaEvent) {
        char m[96]{}; snprintf(m, sizeof(m), "%d-KILL STREAK! (Total DMG: %d)", kills, totDmg); g_api->EmitLuaEvent("milestone_reached", m);
    }
    char hBuf[32]{}, kBuf[32]{}, bBuf[32]{};
    snprintf(hBuf, sizeof(hBuf), "%d", hits); snprintf(kBuf, sizeof(kBuf), "%d", kills); snprintf(bBuf, sizeof(bBuf), "%d", dmgInt > prevBest ? dmgInt : prevBest);
    if (g_api->SetSharedState) { g_api->SetSharedState("customPluginHits", hBuf); g_api->SetSharedState("customPluginKills", kBuf); g_api->SetSharedState("customPluginBestHit", bBuf); }
    if (g_api->GetPluginConfigInt && g_api->SetPluginConfigInt && g_api->EmitLuaEvent) {
        if (hits >= 1 && g_api->GetPluginConfigInt("CustomPluginTemplate", "ach_firstBlood", 0) == 0) {
            g_api->SetPluginConfigInt("CustomPluginTemplate", "ach_firstBlood", 1);
            g_api->EmitLuaEvent("achievement_unlocked", "FIRST BLOOD");
        }
        if (dmgInt >= 30 && g_api->GetPluginConfigInt("CustomPluginTemplate", "ach_heavyHitter", 0) == 0) {
            g_api->SetPluginConfigInt("CustomPluginTemplate", "ach_heavyHitter", 1);
            g_api->EmitLuaEvent("achievement_unlocked", "HEAVY HITTER (30+ DMG)");
        }
        if (kills >= 25 && g_api->GetPluginConfigInt("CustomPluginTemplate", "ach_slayer", 0) == 0) {
            g_api->SetPluginConfigInt("CustomPluginTemplate", "ach_slayer", 1);
            g_api->EmitLuaEvent("achievement_unlocked", "SLAYER (25 Kills)");
        }
    }
    if (g_api->EmitLuaEvent) g_api->EmitLuaEvent("combat_ack", payload ? payload : hBuf);
}


static ULONGLONG g_startTick = 0;
static void FnGetUptimeSec(const char*, char* outBuf, size_t bufSize) {
    snprintf(outBuf, bufSize, "%.1fs", (GetTickCount64() - g_startTick) / 1000.0);
}
static void FnGetSessionSummary(const char*, char* outBuf, size_t bufSize) {
    int s = g_api && g_api->GetPluginConfigInt ? g_api->GetPluginConfigInt("CustomPluginTemplate", "sessionCount", 0) : 0;
    int k = g_api && g_api->GetPluginConfigInt ? g_api->GetPluginConfigInt("CustomPluginTemplate", "killCount", 0) : 0;
    int b = g_api && g_api->GetPluginConfigInt ? g_api->GetPluginConfigInt("CustomPluginTemplate", "bestHit", 0) : 0;
    snprintf(outBuf, bufSize, "Sessions:%d Kills:%d BestHit:%d", s, k, b);
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api;
    if (!g_api || g_api->apiVersion < 8) return false;
    int sessions = g_api->IncrementPluginConfigInt ? g_api->IncrementPluginConfigInt("CustomPluginTemplate", "sessionCount", 1, 0) : 1;
    int pings = g_api->GetPluginConfigInt ? g_api->GetPluginConfigInt("CustomPluginTemplate", "pingCount", 0) : 0;
    int cells = g_api->GetPluginConfigInt ? g_api->GetPluginConfigInt("CustomPluginTemplate", "cellsVisited", 0) : 0;
    int hits = g_api->GetPluginConfigInt ? g_api->GetPluginConfigInt("CustomPluginTemplate", "combatHits", 0) : 0;
    int kills = g_api->GetPluginConfigInt ? g_api->GetPluginConfigInt("CustomPluginTemplate", "killCount", 0) : 0;
    int best = g_api->GetPluginConfigInt ? g_api->GetPluginConfigInt("CustomPluginTemplate", "bestHit", 0) : 0;
    if (g_api->Log) g_api->Log("[CustomPlugin] Initialized SDK v%u (sessions=%d, hits=%d, kills=%d, best=%d)", g_api->apiVersion, sessions, hits, kills, best);
    char sBuf[32]{}, pBuf[32]{}, cBuf[32]{}, hBuf[32]{}, kBuf[32]{}, bBuf[32]{};
    snprintf(sBuf, sizeof(sBuf), "%d", sessions); snprintf(pBuf, sizeof(pBuf), "%d", pings);
    snprintf(cBuf, sizeof(cBuf), "%d", cells); snprintf(hBuf, sizeof(hBuf), "%d", hits);
    snprintf(kBuf, sizeof(kBuf), "%d", kills); snprintf(bBuf, sizeof(bBuf), "%d", best);
    if (g_api->SetSharedState) {
        g_api->SetSharedState("customPluginActive", "1"); g_api->SetSharedState("customPluginSessions", sBuf);
        g_api->SetSharedState("customPluginPings", pBuf); g_api->SetSharedState("customPluginCells", cBuf);
        g_api->SetSharedState("customPluginHits", hBuf); g_api->SetSharedState("customPluginKills", kBuf); g_api->SetSharedState("customPluginBestHit", bBuf);
    }
    g_startTick = GetTickCount64();
    if (g_api->ResolveAddress) g_api->ResolveAddress("Host::DosHeader", "4D 5A 90 00");
    if (g_api->RegisterNativeFunction) {
        g_api->RegisterNativeFunction("GetUptimeSec", &FnGetUptimeSec);
        g_api->RegisterNativeFunction("GetSessionSummary", &FnGetSessionSummary);
    }
    if (g_api->RegisterCommandListener) {
        g_api->RegisterCommandListener("LUA_EXEC", [](const char*, const char* pay) { if (g_api && g_api->EmitLuaEvent && pay) g_api->EmitLuaEvent("lua_eval", pay); });
        g_api->RegisterCommandListener("custom_ping", &OnCustomPing);
        g_api->RegisterCommandListener("cell_changed", &OnCellChanged);
        g_api->RegisterCommandListener("combat_hit", &OnCombatHit);
    }
    if (g_api->EmitLuaEvent) g_api->EmitLuaEvent("custom_ready", "sdk_v8_online");
    return true;
}

extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    if (g_api && g_api->UnregisterCommandListener) {
        g_api->UnregisterCommandListener("LUA_EXEC");
        g_api->UnregisterCommandListener("custom_ping");
        g_api->UnregisterCommandListener("cell_changed");
        g_api->UnregisterCommandListener("combat_hit");
    }
    if (g_api && g_api->SetSharedState) {
        for (const char* k : {"customPluginActive","customPluginSessions","customPluginPings","customPluginCells","customPluginHits","customPluginKills","customPluginBestHit","customPluginLastCell","customPluginLastReply"}) g_api->SetSharedState(k, "");
    }
    if (g_api && g_api->Log) g_api->Log("[CustomPlugin] Unloaded cleanly.");
}
