#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "openmw_native_api.h"

struct PhysBody {
    std::string id;
    double x = 0, y = 0, z = 0;
    double vx = 0, vy = 0, vz = 0;
    double grav = -680.0;
    double groundZ = 0.0;
    int bounces = 0;
    bool active = true;
};

static const OpenMWPluginAPI* g_api = nullptr;
static std::atomic<bool> g_run{false};
static std::thread g_simThread;
static std::mutex g_mtx;
static std::vector<PhysBody> g_bodies;
static double g_px = 0, g_py = 0, g_pz = 0, g_pyaw = 0;

static void OnSpawn(const char*, const char* pay) {
    if (!pay) return;
    char id[64] = "body";
    double x = 0, y = 0, z = 120, vx = 0, vy = 450, vz = 220, gr = -680.0, gz = 0.0;
    if (sscanf(pay, "%63[^|]|%lf|%lf|%lf|%lf|%lf|%lf|%lf|%lf", id, &x, &y, &z, &vx, &vy, &vz, &gr, &gz) < 1) return;
    std::lock_guard<std::mutex> lk(g_mtx);
    for (auto& b : g_bodies) {
        if (b.id == id) { b = PhysBody{id, x, y, z, vx, vy, vz, gr, gz, 0, true}; return; }
    }
    if (g_bodies.size() < 128) g_bodies.push_back(PhysBody{id, x, y, z, vx, vy, vz, gr, gz, 0, true});
}

static void OnImpulse(const char*, const char* pay) {
    if (!pay) return;
    char id[64] = ""; double ix = 0, iy = 0, iz = 0;
    if (sscanf(pay, "%63[^|]|%lf|%lf|%lf", id, &ix, &iy, &iz) >= 2) {
        std::lock_guard<std::mutex> lk(g_mtx);
        for (auto& b : g_bodies) if (b.active && b.id == id) { b.vx += ix; b.vy += iy; b.vz += iz; }
    }
}

static void OnPlayer(const char*, const char* pay) {
    if (!pay) return;
    std::lock_guard<std::mutex> lk(g_mtx);
    sscanf(pay, "%lf|%lf|%lf|%lf", &g_px, &g_py, &g_pz, &g_pyaw);
}

static void OnClear(const char*, const char*) {
    std::lock_guard<std::mutex> lk(g_mtx);
    g_bodies.clear();
}

static void SimLoop() {
    LARGE_INTEGER freq{}, t0{}, t1{};
    QueryPerformanceFrequency(&freq);
    const double dt = 1.0 / 120.0;
    int pubDiv = 0;
    while (g_run.load()) {
        QueryPerformanceCounter(&t0);
        std::vector<std::string> impacts;
        std::string radar;
        int activeCnt = 0;
        {
            std::lock_guard<std::mutex> lk(g_mtx);
            for (auto& b : g_bodies) {
                if (!b.active) continue;
                b.vz += b.grav * dt;
                b.vx *= 0.998; b.vy *= 0.998;
                b.x += b.vx * dt; b.y += b.vy * dt; b.z += b.vz * dt;
                if (b.z <= b.groundZ && b.vz < 0.0) {
                    double spd = std::sqrt(b.vx*b.vx + b.vy*b.vy + b.vz*b.vz);
                    b.z = b.groundZ;
                    b.vz = -b.vz * 0.52;
                    b.vx *= 0.72; b.vy *= 0.72;
                    b.bounces++;
                    char ev[160]{};
                    snprintf(ev, sizeof(ev), "%s|%.1f|%.1f|%.1f|%.0f", b.id.c_str(), b.x, b.y, b.z, spd);
                    impacts.emplace_back(ev);
                    if (b.bounces >= 4 || spd < 25.0) b.active = false;
                }
                if (b.active) {
                    activeCnt++;
                    if (activeCnt <= 24) {
                        if (!radar.empty()) radar += ",";
                        char item[96]{};
                        snprintf(item, sizeof(item), "%.24s:%.0f:%.0f:%.0f:%.0f:%.0f", b.id.c_str(), b.x - g_px, b.y - g_py, b.z - g_pz, b.vx, b.vy);
                        radar += item;
                    }
                }
            }
        }
        for (const auto& im : impacts) {
            if (g_api && g_api->EmitLuaEvent) g_api->EmitLuaEvent("physics_impact", im.c_str());
        }
        QueryPerformanceCounter(&t1);
        long stepUs = (long)((t1.QuadPart - t0.QuadPart) * 1000000LL / (freq.QuadPart ? freq.QuadPart : 1));
        if (++pubDiv >= 6 && g_api && g_api->SetSharedState) {
            pubDiv = 0;
            char bCnt[24]{}, uStr[24]{}, pStr[64]{};
            snprintf(bCnt, sizeof(bCnt), "%d", activeCnt);
            snprintf(uStr, sizeof(uStr), "%ld", stepUs);
            snprintf(pStr, sizeof(pStr), "%.0f,%.0f,%.0f,%.2f", g_px, g_py, g_pz, g_pyaw);
            g_api->SetSharedState("physEngineHz", "120");
            g_api->SetSharedState("physBodies", bCnt);
            g_api->SetSharedState("physStepUs", uStr);
            g_api->SetSharedState("physPlayer", pStr);
            g_api->SetSharedState("physRadar", radar.c_str());
        }
        Sleep(8);
    }
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api;
    if (!g_api || g_api->apiVersion < 12) return false;
    if (g_api->RegisterCommandListener) {
        g_api->RegisterCommandListener("PHYS_SPAWN", &OnSpawn);
        g_api->RegisterCommandListener("PHYS_IMPULSE", &OnImpulse);
        g_api->RegisterCommandListener("PHYS_PLAYER", &OnPlayer);
        g_api->RegisterCommandListener("PHYS_CLEAR", &OnClear);
    }
    if (g_api->SetSharedState) { g_api->SetSharedState("physEngineActive", "1"); g_api->SetSharedState("physEngineHz", "120"); }
    g_run.store(true);
    g_simThread = std::thread(SimLoop);
    if (g_api->Log) g_api->Log("[PhysicsEngine] 120Hz C++20 Spatial & Ballistic Solver online (SDK v%u)", g_api->apiVersion);
    return true;
}

extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    g_run.store(false);
    if (g_simThread.joinable()) g_simThread.detach();
    if (g_api && g_api->UnregisterCommandListener) {
        g_api->UnregisterCommandListener("PHYS_SPAWN");
        g_api->UnregisterCommandListener("PHYS_IMPULSE");
        g_api->UnregisterCommandListener("PHYS_PLAYER");
        g_api->UnregisterCommandListener("PHYS_CLEAR");
    }
    if (g_api && g_api->SetSharedState) {
        for (const char* k : {"physEngineActive","physEngineHz","physBodies","physStepUs","physPlayer","physRadar"}) g_api->SetSharedState(k, "");
    }
    if (g_api && g_api->Log) g_api->Log("[PhysicsEngine] Shutdown cleanly.");
}
