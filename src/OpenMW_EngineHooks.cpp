#include <windows.h>
#include <GL/gl.h>
#include <mmsystem.h>
#include <MinHook.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <atomic>
#include <unordered_set>
#include <mutex>
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;
using SdlSwapWindowFn = void(__cdecl*)(void* window);
using WglSwapBuffersFn = BOOL(WINAPI*)(HDC hdc);
using LuaPcallFn = int(__cdecl*)(void* L, int nargs, int nresults, int errfunc);
using LuaCFunction = int(__cdecl*)(void* L);
using LuaPushCClosureFn = void(__cdecl*)(void* L, LuaCFunction fn, int n);
using LuaSetFieldFn = void(__cdecl*)(void* L, int idx, const char* k);
using LuaPushNumberFn = void(__cdecl*)(void* L, double n);
using LuaPushBooleanFn = void(__cdecl*)(void* L, int b);
using LuaPushStringFn = const char*(__cdecl*)(void* L, const char* s);
using LuaToLStringFn = const char*(__cdecl*)(void* L, int idx, size_t* len);
using LuaToNumberFn = double(__cdecl*)(void* L, int idx);
using LuaToBooleanFn = int(__cdecl*)(void* L, int idx);
using LuaCreateTableFn = void(__cdecl*)(void* L, int narr, int nrec);
using LuaSetTopFn = void(__cdecl*)(void* L, int idx);
using LuaGetFenvFn = void(__cdecl*)(void* L, int idx);
using LuaGetFieldFn = void(__cdecl*)(void* L, int idx, const char* k);
using LuaTypeFn = int(__cdecl*)(void* L, int idx);

static SdlSwapWindowFn g_origSdlSwap = nullptr;
static WglSwapBuffersFn g_origWglSwap = nullptr;
static LuaPcallFn g_origLuaPcall = nullptr;
static LuaPushCClosureFn g_luaPushCClosure = nullptr;
static LuaSetFieldFn g_luaSetField = nullptr;
static LuaPushNumberFn g_luaPushNumber = nullptr;
static LuaPushBooleanFn g_luaPushBoolean = nullptr;
static LuaPushStringFn g_luaPushString = nullptr;
static LuaToLStringFn g_luaToLString = nullptr;
static LuaToNumberFn g_luaToNumber = nullptr;
static LuaToBooleanFn g_luaToBoolean = nullptr;
static LuaCreateTableFn g_luaCreateTable = nullptr;
static LuaSetTopFn g_luaSetTop = nullptr;
static LuaGetFenvFn g_luaGetFenv = nullptr;
static LuaGetFieldFn g_luaGetField = nullptr;
static LuaTypeFn g_luaType = nullptr;
static HWND g_gameHwnd = nullptr;
static WNDPROC g_origWndProc = nullptr;
static std::atomic<uint64_t> g_consumedKeys[4] = {};
static void *g_tSdlSwap = nullptr, *g_tWglSwap = nullptr, *g_tLuaPcall = nullptr;
static thread_local bool t_inHook = false;
static std::mutex g_luaMtx;
static std::unordered_set<void*> g_injectedStates;
static std::atomic<void*> g_fastStates[4] = {};
static std::atomic<uint32_t> g_stateCount{0};
static std::atomic<uint64_t> g_luaPcalls{0};
static LARGE_INTEGER g_freq{}, g_lastTick{};
static std::atomic<uint64_t> g_frames{0};
static std::atomic<int> g_targetFps{0};
static std::atomic<double> g_lastFps{60.0};
static std::atomic<double> g_lastFrameMs{16.67};
static std::atomic<bool> g_hudVisible{true};
static HANDLE g_hMap = nullptr, g_hBridge = nullptr;
static char* g_pMap = nullptr;
static const char* g_pBridge = nullptr;

static int __cdecl LuaNative_GetFps(void* L) {
    if (g_luaPushNumber) g_luaPushNumber(L, g_lastFps.load(std::memory_order_relaxed));
    return 1;
}

static int __cdecl LuaNative_GetFrameMs(void* L) {
    if (g_luaPushNumber) g_luaPushNumber(L, g_lastFrameMs.load(std::memory_order_relaxed));
    return 1;
}

static int __cdecl LuaNative_GetLuaStats(void* L) {
    if (g_luaPushNumber) {
        g_luaPushNumber(L, static_cast<double>(g_luaPcalls.load(std::memory_order_relaxed)));
        g_luaPushNumber(L, static_cast<double>(g_stateCount.load(std::memory_order_relaxed)));
        return 2;
    }
    return 0;
}

static int __cdecl LuaNative_Ping(void* L) {
    size_t len = 0;
    const char* msg = g_luaToLString ? g_luaToLString(L, 1, &len) : "ping";
    if (g_api && g_api->Log) g_api->Log("[EngineHooks:LuaVM] C call: %s", msg ? msg : "");
    if (g_luaPushString) g_luaPushString(L, "pong_from_native_c");
    return 1;
}

static int __cdecl LuaNative_GetVersion(void* L) {
    if (g_luaPushNumber) g_luaPushNumber(L, static_cast<double>(g_api ? g_api->apiVersion : OPENMW_NATIVE_API_VERSION));
    return 1;
}

static int __cdecl LuaNative_Call(void* L) {
    size_t nLen = 0, aLen = 0;
    const char* fn = g_luaToLString ? g_luaToLString(L, 1, &nLen) : nullptr;
    const char* arg = g_luaToLString ? g_luaToLString(L, 2, &aLen) : "";
    char out[1024] = {};
    if (g_api && g_api->InvokeNativeFunction && fn) {
        g_api->InvokeNativeFunction(fn, arg ? arg : "", out, sizeof(out));
    }
    if (g_luaPushString) g_luaPushString(L, out);
    return 1;
}

static int __cdecl LuaNative_Resolve(void* L) {
    size_t sLen = 0, pLen = 0;
    const char* sym = g_luaToLString ? g_luaToLString(L, 1, &sLen) : nullptr;
    const char* pat = g_luaToLString ? g_luaToLString(L, 2, &pLen) : nullptr;
    uintptr_t addr = (g_api && g_api->ResolveAddress && sym && pat) ? g_api->ResolveAddress(sym, pat) : 0;
    char hex[32] = {};
    snprintf(hex, sizeof(hex), "0x%llX", (unsigned long long)addr);
    if (g_luaPushString) g_luaPushString(L, hex);
    return 1;
}

static int __cdecl LuaNative_WriteCoSave(void* L) {
    size_t sLen = 0, fLen = 0, dLen = 0;
    const char* slot = g_luaToLString ? g_luaToLString(L, 1, &sLen) : "default";
    const char* fourcc = g_luaToLString ? g_luaToLString(L, 2, &fLen) : "CHIT";
    const char* data = g_luaToLString ? g_luaToLString(L, 3, &dLen) : "";
    bool ok = (g_api && g_api->WriteCoSaveRecord) ? g_api->WriteCoSaveRecord(slot, fourcc, data, dLen) : false;
    if (g_luaPushNumber) g_luaPushNumber(L, ok ? 1.0 : 0.0);
    return 1;
}

static int __cdecl LuaNative_ReadCoSave(void* L) {
    size_t sLen = 0, fLen = 0;
    const char* slot = g_luaToLString ? g_luaToLString(L, 1, &sLen) : "default";
    const char* fourcc = g_luaToLString ? g_luaToLString(L, 2, &fLen) : "CHIT";
    char buf[4096] = {};
    size_t n = (g_api && g_api->ReadCoSaveRecord) ? g_api->ReadCoSaveRecord(slot, fourcc, buf, sizeof(buf) - 1) : 0;
    buf[n] = 0;
    if (g_luaPushString) g_luaPushString(L, buf);
    return 1;
}

static void SetVkConsumed(int vk, bool enable) {
    if (vk <= 0 || vk >= 256) return;
    int word = vk >> 6;
    uint64_t bit = 1ULL << (vk & 63);
    if (enable) g_consumedKeys[word].fetch_or(bit, std::memory_order_relaxed);
    else g_consumedKeys[word].fetch_and(~bit, std::memory_order_relaxed);
}

static bool IsVkConsumed(int vk) {
    if (vk <= 0 || vk >= 256) return false;
    return (g_consumedKeys[vk >> 6].load(std::memory_order_relaxed) & (1ULL << (vk & 63))) != 0;
}

static int __cdecl LuaNative_ExecConsole(void* L) {
    size_t len = 0;
    const char* cmdLine = g_luaToLString ? g_luaToLString(L, 1, &len) : "";
    char reply[1024] = {};
    if (g_api && g_api->ExecuteConsoleCommand && cmdLine) {
        g_api->ExecuteConsoleCommand(cmdLine, reply, sizeof(reply));
    }
    if (g_luaPushString) g_luaPushString(L, reply);
    return 1;
}

static int __cdecl LuaNative_IsKeyDown(void* L) {
    int vk = g_luaToNumber ? static_cast<int>(g_luaToNumber(L, 1)) : 0;
    bool down = (vk > 0 && vk < 256) ? ((GetAsyncKeyState(vk) & 0x8000) != 0) : false;
    if (g_luaPushBoolean) g_luaPushBoolean(L, down ? 1 : 0);
    else if (g_luaPushNumber) g_luaPushNumber(L, down ? 1.0 : 0.0);
    return 1;
}

static int __cdecl LuaNative_ConsumeKey(void* L) {
    int vk = g_luaToNumber ? static_cast<int>(g_luaToNumber(L, 1)) : 0;
    bool en = g_luaToBoolean ? (g_luaToBoolean(L, 2) != 0) : true;
    SetVkConsumed(vk, en);
    if (g_luaPushBoolean) g_luaPushBoolean(L, (vk > 0 && vk < 256) ? 1 : 0);
    else if (g_luaPushNumber) g_luaPushNumber(L, (vk > 0 && vk < 256) ? 1.0 : 0.0);
    return 1;
}

static LRESULT CALLBACK CsseWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_KEYDOWN || msg == WM_KEYUP || msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP) {
        int vk = static_cast<int>(wp & 0xFF);
        if (IsVkConsumed(vk)) return 0;
    }
    return g_origWndProc ? CallWindowProcW(g_origWndProc, hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

static void EnsureWndProcHooked() {
    if (g_origWndProc) return;
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (fg) GetWindowThreadProcessId(fg, &pid);
    if (fg && pid == GetCurrentProcessId()) {
        WNDPROC prev = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(fg, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&CsseWndProc)));
        if (prev && prev != &CsseWndProc) {
            g_gameHwnd = fg;
            g_origWndProc = prev;
            if (g_api && g_api->Log) g_api->Log("[EngineHooks:CSSE] Hooked game WndProc on HWND 0x%p", fg);
        }
    }
}

static void OnSetTargetFpsCmd(const char* channel, const char* payload) {
    (void)channel;
    if (!payload) return;
    int cap = std::atoi(payload);
    if (cap < 0) cap = 0;
    if (cap > 1000) cap = 1000;
    g_targetFps.store(cap, std::memory_order_relaxed);
    if (g_api && g_api->Log) g_api->Log("[EngineHooks] Target FPS cap set to %d", cap);
}

static void InjectLuaVmFunctions(void* L) {
    if (!L || !g_luaPushCClosure || !g_luaSetField) return;
    for (int i = 0; i < 4; ++i) {
        if (g_fastStates[i].load(std::memory_order_acquire) == L) return;
    }
    {
        std::lock_guard<std::mutex> lk(g_luaMtx);
        if (!g_injectedStates.insert(L).second) return;
        g_stateCount.store(static_cast<uint32_t>(g_injectedStates.size()), std::memory_order_relaxed);
        for (int i = 0; i < 4; ++i) {
            void* expected = nullptr;
            if (g_fastStates[i].compare_exchange_strong(expected, L, std::memory_order_release)) break;
        }
    }
    constexpr int LUA_GLOBALSINDEX = -10002;
    g_luaPushCClosure(L, &LuaNative_GetFps, 0);      g_luaSetField(L, LUA_GLOBALSINDEX, "_OpenMWNative_GetFps");
    g_luaPushCClosure(L, &LuaNative_GetFrameMs, 0);  g_luaSetField(L, LUA_GLOBALSINDEX, "_OpenMWNative_GetFrameMs");
    g_luaPushCClosure(L, &LuaNative_GetLuaStats, 0); g_luaSetField(L, LUA_GLOBALSINDEX, "_OpenMWNative_GetLuaStats");
    g_luaPushCClosure(L, &LuaNative_Ping, 0);        g_luaSetField(L, LUA_GLOBALSINDEX, "_OpenMWNative_Ping");
    g_luaPushCClosure(L, &LuaNative_GetVersion, 0);  g_luaSetField(L, LUA_GLOBALSINDEX, "_OpenMWNative_GetVersion");
    g_luaPushCClosure(L, &LuaNative_Call, 0);        g_luaSetField(L, LUA_GLOBALSINDEX, "_OpenMWNative_Call");
    g_luaPushCClosure(L, &LuaNative_Resolve, 0);     g_luaSetField(L, LUA_GLOBALSINDEX, "_OpenMWNative_Resolve");
    g_luaPushCClosure(L, &LuaNative_WriteCoSave, 0); g_luaSetField(L, LUA_GLOBALSINDEX, "_OpenMWNative_WriteCoSave");
    g_luaPushCClosure(L, &LuaNative_ReadCoSave, 0);  g_luaSetField(L, LUA_GLOBALSINDEX, "_OpenMWNative_ReadCoSave");
    g_luaPushCClosure(L, &LuaNative_IsKeyDown, 0);   g_luaSetField(L, LUA_GLOBALSINDEX, "_OpenMWNative_IsKeyDown");
    g_luaPushCClosure(L, &LuaNative_ConsumeKey, 0);  g_luaSetField(L, LUA_GLOBALSINDEX, "_OpenMWNative_ConsumeKey");

    if (g_luaCreateTable) {
        g_luaCreateTable(L, 0, 12);
        g_luaPushCClosure(L, &LuaNative_GetVersion, 0);  g_luaSetField(L, -2, "getVersion");
        g_luaPushCClosure(L, &LuaNative_Call, 0);        g_luaSetField(L, -2, "call");
        g_luaPushCClosure(L, &LuaNative_Resolve, 0);     g_luaSetField(L, -2, "resolve");
        g_luaPushCClosure(L, &LuaNative_WriteCoSave, 0); g_luaSetField(L, -2, "writeCoSave");
        g_luaPushCClosure(L, &LuaNative_ReadCoSave, 0);  g_luaSetField(L, -2, "readCoSave");
        g_luaPushCClosure(L, &LuaNative_IsKeyDown, 0);   g_luaSetField(L, -2, "isKeyDown");
        g_luaPushCClosure(L, &LuaNative_ConsumeKey, 0);  g_luaSetField(L, -2, "consumeKey");
        g_luaPushCClosure(L, &LuaNative_GetFps, 0);      g_luaSetField(L, -2, "getFps");
        g_luaPushCClosure(L, &LuaNative_GetFrameMs, 0);  g_luaSetField(L, -2, "getFrameMs");
        g_luaPushCClosure(L, &LuaNative_GetLuaStats, 0); g_luaSetField(L, -2, "getLuaStats");
        g_luaPushCClosure(L, &LuaNative_Ping, 0);        g_luaSetField(L, -2, "ping");
        g_luaPushCClosure(L, &LuaNative_ExecConsole, 0); g_luaSetField(L, -2, "execConsole");
        g_luaSetField(L, LUA_GLOBALSINDEX, "csse");
    }
    if (g_api && g_api->Log) g_api->Log("[EngineHooks:CSSE] Bound csse.* table & C globals into lua_State* 0x%p", L);
}

static int __cdecl Detour_LuaPcall(void* L, int nargs, int nresults, int errfunc) {
    g_luaPcalls.fetch_add(1, std::memory_order_relaxed);
    InjectLuaVmFunctions(L);
    if (L && g_luaGetFenv && g_luaGetField && g_luaType && g_luaSetField && g_luaSetTop) {
        g_luaGetFenv(L, -(nargs + 1));
        if (g_luaType(L, -1) == 5) {
            g_luaGetField(L, -1, "csse");
            int t = g_luaType(L, -1);
            g_luaSetTop(L, -2);
            if (t == 0) { g_luaGetField(L, -10002, "csse"); g_luaSetField(L, -2, "csse"); } g_luaGetField(L, -1, "_G"); if (g_luaType(L, -1) == 5) { g_luaGetField(L, -10002, "csse"); g_luaSetField(L, -2, "csse"); } g_luaSetTop(L, -2); g_luaGetField(L, -1, "_G"); if (g_luaType(L, -1) == 5) { g_luaGetField(L, -10002, "csse"); g_luaSetField(L, -2, "csse"); } g_luaSetTop(L, -2);
        }
        g_luaSetTop(L, -2);
    }
    return g_origLuaPcall ? g_origLuaPcall(L, nargs, nresults, errfunc) : 0;
}

static void OnFramePreSwap() {
    if (t_inHook) return;
    t_inHook = true;
    EnsureWndProcHooked();
    static bool wasF7 = false;
    bool f7Down = (GetAsyncKeyState(VK_F7) & 0x8000) != 0;
    if (f7Down && !wasF7) g_hudVisible.store(!g_hudVisible.load(std::memory_order_relaxed), std::memory_order_relaxed);
    wasF7 = f7Down;

    int cap = g_targetFps.load(std::memory_order_relaxed);
    LARGE_INTEGER now{};
    if (cap > 0 && g_lastTick.QuadPart > 0 && g_freq.QuadPart > 0) {
        double targetTicks = (double)g_freq.QuadPart / (double)cap;
        QueryPerformanceCounter(&now);
        while ((double)(now.QuadPart - g_lastTick.QuadPart) < targetTicks) {
            if ((targetTicks - (double)(now.QuadPart - g_lastTick.QuadPart)) * 1000.0 / (double)g_freq.QuadPart > 2.0) Sleep(1);
            QueryPerformanceCounter(&now);
        }
    }

    QueryPerformanceCounter(&now);
    uint64_t f = g_frames.fetch_add(1, std::memory_order_relaxed) + 1;
    double fps = g_lastFps.load(std::memory_order_relaxed);
    double dtMs = g_lastFrameMs.load(std::memory_order_relaxed);
    if (g_lastTick.QuadPart > 0 && g_freq.QuadPart > 0) {
        dtMs = (double)(now.QuadPart - g_lastTick.QuadPart) * 1000.0 / (double)g_freq.QuadPart;
        if (dtMs > 0.01) {
            fps = 1000.0 / dtMs;
            g_lastFps.store(fps, std::memory_order_relaxed);
            g_lastFrameMs.store(dtMs, std::memory_order_relaxed);
        }
        if (g_pMap && (f % 4 == 0)) {
            snprintf(g_pMap, 512, "frames=%llu\nframeMs=%.2f\nrealFps=%.1f\ntargetFps=%d\n", (unsigned long long)f, dtMs, fps, cap);
        }
        if (g_api && g_api->SetSharedState && (f % 16 == 0)) {
            char bFps[32], bMs[32], bCalls[32], bStates[16];
            snprintf(bFps, sizeof(bFps), "%.1f", fps);
            snprintf(bMs, sizeof(bMs), "%.2f", dtMs);
            snprintf(bCalls, sizeof(bCalls), "%llu", (unsigned long long)g_luaPcalls.load(std::memory_order_relaxed));
            snprintf(bStates, sizeof(bStates), "%u", g_stateCount.load(std::memory_order_relaxed));
            g_api->SetSharedState("hook.fps", bFps);
            g_api->SetSharedState("hook.frametime_ms", bMs);
            g_api->SetSharedState("hook.lua_pcalls", bCalls);
            g_api->SetSharedState("hook.lua_states", bStates);
        }
    }
    g_lastTick = now;
    t_inHook = false;
}

static void __cdecl Detour_SdlSwapWindow(void* window) { OnFramePreSwap(); if (g_origSdlSwap) g_origSdlSwap(window); }
static BOOL WINAPI Detour_WglSwapBuffers(HDC hdc) { if (!g_tSdlSwap) OnFramePreSwap(); return g_origWglSwap ? g_origWglSwap(hdc) : TRUE; }

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api; timeBeginPeriod(1); QueryPerformanceFrequency(&g_freq);
    if (g_api && g_api->RegisterCommandListener) {
        g_api->RegisterCommandListener("SetTargetFps", &OnSetTargetFpsCmd);
    }
    g_hMap = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 512, "Local\\OpenMW_EngineFrame");
    if (g_hMap) g_pMap = (char*)MapViewOfFile(g_hMap, FILE_MAP_ALL_ACCESS, 0, 0, 512);
    MH_STATUS st = MH_Initialize();
    if (st != MH_OK && st != MH_ERROR_ALREADY_INITIALIZED) return false;

    HMODULE hSdl = GetModuleHandleA("SDL2.dll"); if (!hSdl) hSdl = LoadLibraryA("SDL2.dll");
    g_tSdlSwap = hSdl ? (void*)GetProcAddress(hSdl, "SDL_GL_SwapWindow") : nullptr;
    if (g_tSdlSwap && MH_CreateHook(g_tSdlSwap, (void*)&Detour_SdlSwapWindow, (void**)&g_origSdlSwap) == MH_OK) {
        MH_EnableHook(g_tSdlSwap);
        if (g_api && g_api->Log) g_api->Log("[EngineHooks] Hooked SDL2!SDL_GL_SwapWindow at 0x%p", g_tSdlSwap);
    } else {
        g_tSdlSwap = nullptr;
        HMODULE hGdi = GetModuleHandleA("gdi32.dll");
        g_tWglSwap = hGdi ? (void*)GetProcAddress(hGdi, "SwapBuffers") : nullptr;
        if (g_tWglSwap && MH_CreateHook(g_tWglSwap, (void*)&Detour_WglSwapBuffers, (void**)&g_origWglSwap) == MH_OK) MH_EnableHook(g_tWglSwap);
    }

    HMODULE hLua = GetModuleHandleA("lua51.dll"); if (!hLua) hLua = LoadLibraryA("lua51.dll");
    if (hLua) {
        g_luaPushCClosure = (LuaPushCClosureFn)(void*)GetProcAddress(hLua, "lua_pushcclosure");
        g_luaPushBoolean  = (LuaPushBooleanFn)(void*)GetProcAddress(hLua, "lua_pushboolean");
        g_luaToNumber     = (LuaToNumberFn)(void*)GetProcAddress(hLua, "lua_tonumber");
        g_luaToBoolean    = (LuaToBooleanFn)(void*)GetProcAddress(hLua, "lua_toboolean");
        g_luaCreateTable  = (LuaCreateTableFn)(void*)GetProcAddress(hLua, "lua_createtable");
        g_luaSetTop       = (LuaSetTopFn)(void*)GetProcAddress(hLua, "lua_settop");
        g_luaGetFenv      = (LuaGetFenvFn)(void*)GetProcAddress(hLua, "lua_getfenv");
        g_luaGetField     = (LuaGetFieldFn)(void*)GetProcAddress(hLua, "lua_getfield");
        g_luaType         = (LuaTypeFn)(void*)GetProcAddress(hLua, "lua_type");
        g_luaSetField     = (LuaSetFieldFn)(void*)GetProcAddress(hLua, "lua_setfield");
        g_luaPushNumber   = (LuaPushNumberFn)(void*)GetProcAddress(hLua, "lua_pushnumber");
        g_luaPushString   = (LuaPushStringFn)(void*)GetProcAddress(hLua, "lua_pushstring");
        g_luaToLString    = (LuaToLStringFn)(void*)GetProcAddress(hLua, "lua_tolstring");
        g_tLuaPcall       = (void*)GetProcAddress(hLua, "lua_pcall");
        if (g_tLuaPcall && MH_CreateHook(g_tLuaPcall, (void*)&Detour_LuaPcall, (void**)&g_origLuaPcall) == MH_OK) {
            MH_EnableHook(g_tLuaPcall);
            if (g_api && g_api->Log) g_api->Log("[EngineHooks:LuaVM] Hooked lua51!lua_pcall at 0x%p", g_tLuaPcall);
        }
    }
    return (g_tSdlSwap != nullptr || g_tWglSwap != nullptr);
}

extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
if (g_api && g_api->UnregisterCommandListener) {
g_api->UnregisterCommandListener("SetTargetFps");
}
if (g_tSdlSwap) { MH_DisableHook(g_tSdlSwap); MH_RemoveHook(g_tSdlSwap); g_tSdlSwap = nullptr; }
if (g_tWglSwap) { MH_DisableHook(g_tWglSwap); MH_RemoveHook(g_tWglSwap); g_tWglSwap = nullptr; }
if (g_tLuaPcall) { MH_DisableHook(g_tLuaPcall); MH_RemoveHook(g_tLuaPcall); g_tLuaPcall = nullptr; }
MH_Uninitialize();
if (g_pBridge) { UnmapViewOfFile(g_pBridge); g_pBridge = nullptr; }
if (g_pMap) { UnmapViewOfFile(g_pMap); g_pMap = nullptr; }
if (g_hBridge) { CloseHandle(g_hBridge); g_hBridge = nullptr; }
if (g_hMap) { CloseHandle(g_hMap); g_hMap = nullptr; }
timeEndPeriod(1);
}