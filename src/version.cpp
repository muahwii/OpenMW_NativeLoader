#define NOVER
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <cstdio>
#include <cstdarg>
#include <vector>
#include <string>
#include "openmw_native_api.h"

static HMODULE g_realVersion = nullptr;
static FILE* g_logFile = nullptr;
static uintptr_t g_exeBase = 0;
static size_t g_exeSize = 0;

struct LoadedPlugin {
    HMODULE mod;
    std::string name;
    OpenMWPluginShutdownFn shutdown;
};
static std::vector<LoadedPlugin> g_plugins;

static void NativeLog(const char* fmt, ...) {
    if (!g_logFile) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    fprintf(g_logFile, "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list args;
    va_start(args, fmt);
    vfprintf(g_logFile, fmt, args);
    va_end(args);
    fprintf(g_logFile, "\n");
    fflush(g_logFile);
}

static uintptr_t NativeFindPattern(const char* pattern) {
    if (!g_exeBase || !g_exeSize || !pattern) return 0;
    std::vector<int> bytes;
    const char* p = pattern;
    while (*p) {
        while (*p == ' ') p++;
        if (!*p) break;
        if (*p == '?') {
            bytes.push_back(-1);
            while (*p == '?') p++;
        } else {
            bytes.push_back((int)strtoul(p, const_cast<char**>(&p), 16));
        }
    }
    if (bytes.empty()) return 0;
    const uint8_t* scan = reinterpret_cast<const uint8_t*>(g_exeBase);
    size_t len = bytes.size();
    for (size_t i = 0; i + len <= g_exeSize; ++i) {
        bool ok = true;
        for (size_t j = 0; j < len; ++j) {
            if (bytes[j] != -1 && scan[i + j] != static_cast<uint8_t>(bytes[j])) {
                ok = false;
                break;
            }
        }
        if (ok) return g_exeBase + i;
    }
    return 0;
}

static void InitRealVersion() {
    if (g_realVersion) return;
    char sysDir[MAX_PATH];
    GetSystemDirectoryA(sysDir, MAX_PATH);
    strcat_s(sysDir, "\\version.dll");
    g_realVersion = LoadLibraryA(sysDir);
}

#define PROXY_FN(name) \
    extern "C" __declspec(dllexport) void* WINAPI proxy_##name(void* a, void* b, void* c, void* d, void* e, void* f) { \
        InitRealVersion(); \
        using Fn = void* (WINAPI*)(void*, void*, void*, void*, void*, void*); \
        static Fn fn = reinterpret_cast<Fn>(GetProcAddress(g_realVersion, #name)); \
        return fn ? fn(a, b, c, d, e, f) : nullptr; \
    }

PROXY_FN(GetFileVersionInfoA)
PROXY_FN(GetFileVersionInfoByHandle)
PROXY_FN(GetFileVersionInfoExA)
PROXY_FN(GetFileVersionInfoExW)
PROXY_FN(GetFileVersionInfoSizeA)
PROXY_FN(GetFileVersionInfoSizeExA)
PROXY_FN(GetFileVersionInfoSizeExW)
PROXY_FN(GetFileVersionInfoSizeW)
PROXY_FN(GetFileVersionInfoW)
PROXY_FN(VerFindFileA)
PROXY_FN(VerFindFileW)
PROXY_FN(VerInstallFileA)
PROXY_FN(VerInstallFileW)
PROXY_FN(VerLanguageNameA)
PROXY_FN(VerLanguageNameW)
PROXY_FN(VerQueryValueA)
PROXY_FN(VerQueryValueW)

static DWORD WINAPI LoaderThread(LPVOID) {
    char exePath[MAX_PATH];
    GetModuleFileNameA(nullptr, exePath, MAX_PATH);
    std::string dir(exePath);
    size_t slash = dir.find_last_of("\\/");
    if (slash != std::string::npos) dir = dir.substr(0, slash);

    std::string logPath = dir + "\\OpenMW_NativeLoader.log";
    fopen_s(&g_logFile, logPath.c_str(), "w");

    HMODULE hExe = GetModuleHandleA(nullptr);
    MODULEINFO mi{};
    if (GetModuleInformation(GetCurrentProcess(), hExe, &mi, sizeof(mi))) {
        g_exeBase = reinterpret_cast<uintptr_t>(mi.lpBaseOfDll);
        g_exeSize = mi.SizeOfImage;
    }

    NativeLog("=== OpenMW Native Plugin Loader v1.0 Initialized ===");
    NativeLog("Host Executable: %s (Base: 0x%llX, Size: %zu bytes)", exePath, (unsigned long long)g_exeBase, g_exeSize);

    std::string pluginDir = dir + "\\OpenMW_Plugins";
    CreateDirectoryA(pluginDir.c_str(), nullptr);

    OpenMWPluginAPI api{};
    api.apiVersion = OPENMW_NATIVE_API_VERSION;
    api.exeBase = g_exeBase;
    api.exeSize = g_exeSize;
    api.Log = &NativeLog;
    api.FindPattern = &NativeFindPattern;

    WIN32_FIND_DATAA fd{};
    std::string search = pluginDir + "\\*.dll";
    HANDLE hFind = FindFirstFileA(search.c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            std::string fullPath = pluginDir + "\\" + fd.cFileName;
            HMODULE mod = LoadLibraryA(fullPath.c_str());
            if (!mod) {
                NativeLog("[ERROR] Failed to load plugin: %s (err=%lu)", fd.cFileName, GetLastError());
                continue;
            }
            auto initFn = reinterpret_cast<OpenMWPluginInitFn>(GetProcAddress(mod, "OpenMWPlugin_Init"));
            auto shutFn = reinterpret_cast<OpenMWPluginShutdownFn>(GetProcAddress(mod, "OpenMWPlugin_Shutdown"));
            if (!initFn) {
                NativeLog("[WARN] %s has no OpenMWPlugin_Init export; unloading.", fd.cFileName);
                FreeLibrary(mod);
                continue;
            }
            if (initFn(&api)) {
                NativeLog("[OK] Loaded native plugin: %s", fd.cFileName);
                g_plugins.push_back({mod, fd.cFileName, shutFn});
            } else {
                NativeLog("[WARN] %s returned false from OpenMWPlugin_Init; unloading.", fd.cFileName);
                FreeLibrary(mod);
            }
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }
    NativeLog("Total active native plugins: %zu", g_plugins.size());
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinst);
        InitRealVersion();
        CreateThread(nullptr, 0, LoaderThread, nullptr, 0, nullptr);
    } else if (reason == DLL_PROCESS_DETACH) {
        for (auto& p : g_plugins) {
            if (p.shutdown) p.shutdown();
            if (p.mod) FreeLibrary(p.mod);
        }
        if (g_logFile) fclose(g_logFile);
    }
    return TRUE;
}
