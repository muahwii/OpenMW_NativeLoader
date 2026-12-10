#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <atomic>
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;
using SwapBuffersFn = BOOL (WINAPI*)(HDC hdc);
static SwapBuffersFn g_origSwapBuffers = nullptr;
static uintptr_t g_targetAddr = 0;

static LARGE_INTEGER g_freq{}, g_lastTick{};
static std::atomic<uint64_t> g_frames{0};
static std::atomic<int> g_targetFps{0};
static HANDLE g_hMap = nullptr, g_hBridge = nullptr;
static char* g_pMap = nullptr;
static const char* g_pBridge = nullptr;

static BOOL WINAPI Detour_SwapBuffers(HDC hdc) {
    if (!g_pBridge) {
        if (!g_hBridge) g_hBridge = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\OpenMW_NativeBridge");
        if (g_hBridge) g_pBridge = (const char*)MapViewOfFile(g_hBridge, FILE_MAP_READ, 0, 0, 4096);
    }
    if (g_pBridge) {
        if (const char* s = strstr(g_pBridge, "targetFps=")) {
            int tf = atoi(s + 10);
            if (tf >= 0 && tf <= 500) g_targetFps.store(tf, std::memory_order_relaxed);
        }
    }

    int cap = g_targetFps.load(std::memory_order_relaxed);
    if (cap > 0 && g_lastTick.QuadPart > 0 && g_freq.QuadPart > 0) {
        double targetTicks = (double)g_freq.QuadPart / (double)cap;
        LARGE_INTEGER cur{};
        QueryPerformanceCounter(&cur);
        while ((double)(cur.QuadPart - g_lastTick.QuadPart) < targetTicks) {
            double remMs = (targetTicks - (double)(cur.QuadPart - g_lastTick.QuadPart)) * 1000.0 / (double)g_freq.QuadPart;
            if (remMs > 2.0) Sleep(1);
            QueryPerformanceCounter(&cur);
        }
    }

    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    uint64_t f = g_frames.fetch_add(1, std::memory_order_relaxed) + 1;
    if (g_lastTick.QuadPart > 0 && g_freq.QuadPart > 0) {
        double dtMs = (double)(now.QuadPart - g_lastTick.QuadPart) * 1000.0 / (double)g_freq.QuadPart;
        double fps = (dtMs > 0.01) ? (1000.0 / dtMs) : 0.0;
        if (g_pMap && (f % 4 == 0)) {
            snprintf(g_pMap, 512, "frames=%llu\nframeMs=%.2f\nrealFps=%.1f\ntargetFps=%d\n",
                (unsigned long long)f, dtMs, fps, cap);
        }
    }
    g_lastTick = now;
    return g_origSwapBuffers ? g_origSwapBuffers(hdc) : FALSE;
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api;
    if (!g_api || !g_api->HookFunction) return false;
    timeBeginPeriod(1);
    QueryPerformanceFrequency(&g_freq);
    g_hMap = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 512, "Local\\OpenMW_EngineFrame");
    if (g_hMap) g_pMap = (char*)MapViewOfFile(g_hMap, FILE_MAP_ALL_ACCESS, 0, 0, 512);

    HMODULE hGl = GetModuleHandleA("opengl32.dll");
    if (!hGl) hGl = LoadLibraryA("opengl32.dll");
    g_targetAddr = hGl ? (uintptr_t)GetProcAddress(hGl, "SwapBuffers") : 0;
    if (!g_targetAddr) return false;

    if (g_api->HookFunction(g_targetAddr, (void*)&Detour_SwapBuffers, (void**)&g_origSwapBuffers, 15)) {
        if (g_api->Log) g_api->Log("[EngineHooks] Hooked opengl32!SwapBuffers + QPC FramePacer at 0x%llX", (unsigned long long)g_targetAddr);
        return true;
    }
    return false;
}

extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    if (g_api && g_api->UnhookFunction && g_targetAddr && g_origSwapBuffers) {
        g_api->UnhookFunction(g_targetAddr, (void*)g_origSwapBuffers, 15);
        g_origSwapBuffers = nullptr; g_targetAddr = 0;
    }
    if (g_pBridge) { UnmapViewOfFile(g_pBridge); g_pBridge = nullptr; }
    if (g_hBridge) { CloseHandle(g_hBridge); g_hBridge = nullptr; }
    if (g_pMap) { UnmapViewOfFile(g_pMap); g_pMap = nullptr; }
    if (g_hMap) { CloseHandle(g_hMap); g_hMap = nullptr; }
    timeEndPeriod(1);
}