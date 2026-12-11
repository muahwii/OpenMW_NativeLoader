#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <atomic>
#include <cstdint>
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;
static std::atomic<bool> g_running{false};
static HANDLE g_worker = nullptr;
static std::atomic<uint32_t> g_hookCalls{0};

using SampleTargetFn = int (__fastcall*)(int a, int b);
static SampleTargetFn g_origSampleTarget = nullptr;
static uintptr_t g_hookedAddr = 0;

extern "C" __declspec(noinline) int __fastcall SampleTarget(int a, int b) {
    volatile int acc = a + b;
    acc += 10;
    acc -= 5;
    return acc;
}

static int __fastcall Detour_SampleTarget(int a, int b) {
    g_hookCalls.fetch_add(1, std::memory_order_relaxed);
    int base = g_origSampleTarget ? g_origSampleTarget(a, b) : (a + b);
    return base * 2;
}

static DWORD WINAPI WorkerThread(LPVOID) {
    int check = SampleTarget(3, 4);
    if (g_api && g_api->Log) {
        g_api->Log("[NativeExt] Detour test result: SampleTarget(3, 4) = %d (expected 24, hookCalls=%u)",
            check, g_hookCalls.load());
    }
    while (g_running.load()) {
        if (GetAsyncKeyState(VK_F10) & 1) {
            int val = SampleTarget(10, 5);
            if (g_api && g_api->Log) {
                g_api->Log("[NativeExt] F10 -> SampleTarget(10, 5)=%d | totalHookCalls=%u | exeBase=0x%llX",
                    val, g_hookCalls.load(), (unsigned long long)(g_api ? g_api->exeBase : 0));
            }
        }
        Sleep(50);
    }
    return 0;
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api;
    if (!g_api) return false;
    if (g_api->Log) {
        g_api->Log("[NativeExt] Initializing SDK v%u reference plugin...", g_api->apiVersion);
        if (g_api->FindPattern) {
            uintptr_t match = g_api->FindPattern("48 89 5C 24 ? 57 48 83 EC 20");
            g_api->Log("[NativeExt] AoB scan match: 0x%llX (RVA +0x%llX)",
                (unsigned long long)match, match ? (unsigned long long)(match - g_api->exeBase) : 0ULL);
        }
    }
    if (g_api->apiVersion >= 2 && g_api->HookFunction) {
        g_hookedAddr = reinterpret_cast<uintptr_t>(&SampleTarget);
        if (g_api->HookFunction(g_hookedAddr, reinterpret_cast<void*>(&Detour_SampleTarget),
                reinterpret_cast<void**>(&g_origSampleTarget), 16)) {
            if (g_api->Log) {
                g_api->Log("[NativeExt] Installed x64 detour at 0x%llX (trampoline=0x%llX)",
                    (unsigned long long)g_hookedAddr, (unsigned long long)g_origSampleTarget);
            }
        }
    }
    g_running.store(true);
    g_worker = CreateThread(nullptr, 0, WorkerThread, nullptr, 0, nullptr);
    return true;
}

extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    g_running.store(false);
    if (g_worker) {
        WaitForSingleObject(g_worker, 1000);
        CloseHandle(g_worker);
        g_worker = nullptr;
    }
    if (g_api && g_api->UnhookFunction && g_hookedAddr && g_origSampleTarget) {
        g_api->UnhookFunction(g_hookedAddr, reinterpret_cast<void*>(g_origSampleTarget), 16);
        g_origSampleTarget = nullptr;
        g_hookedAddr = 0;
    }
}
