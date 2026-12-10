#include <windows.h>
#include <xinput.h>
#include <atomic>
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;
static std::atomic<bool> g_running{false};
static HANDLE g_worker = nullptr;

static void PulseController(WORD leftMotor, WORD rightMotor, DWORD ms) {
    using XInputSetStateFn = DWORD (WINAPI*)(DWORD, XINPUT_VIBRATION*);
    static HMODULE hXInput = LoadLibraryA("xinput1_4.dll");
    if (!hXInput) hXInput = LoadLibraryA("xinput9_1_0.dll");
    static auto fn = hXInput ? reinterpret_cast<XInputSetStateFn>(GetProcAddress(hXInput, "XInputSetState")) : nullptr;
    if (!fn) return;
    XINPUT_VIBRATION vib{leftMotor, rightMotor};
    fn(0, &vib);
    Sleep(ms);
    XINPUT_VIBRATION stop{0, 0};
    fn(0, &stop);
}

static DWORD WINAPI WorkerThread(LPVOID) {
    PulseController(18000, 18000, 120);
    while (g_running.load()) {
        if (GetAsyncKeyState(VK_F10) & 1) {
            if (g_api && g_api->Log) {
                g_api->Log("[NativeExt] F10 pressed - Native C++ runtime hook alive! (Base=0x%llX)", (unsigned long long)g_api->exeBase);
            }
            PulseController(32000, 32000, 150);
        }
        Sleep(50);
    }
    return 0;
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api;
    if (g_api && g_api->Log) {
        g_api->Log("[NativeExt] Initializing native C++ extension plugin...");
        uintptr_t samplePrologue = g_api->FindPattern("48 89 5C 24 ? 57 48 83 EC 20");
        g_api->Log("[NativeExt] Sample x64 prologue scan result: 0x%llX", (unsigned long long)samplePrologue);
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
}
