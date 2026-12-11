#include <csignal>
#include <exception>
#define NOVER
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <cstdio>
#include <share.h>
#include <cstdarg>
#include <vector>
#include <string>
#include <atomic>
#include <map>
#include <mutex>
#include <set>
#include <queue>
#include <thread>
#include <condition_variable>
#include "openmw_native_api.h"

static HMODULE g_rv = nullptr;
static FILE* g_log = nullptr;
static uintptr_t g_base = 0;
static size_t g_sz = 0;
static std::atomic<bool> g_alive{true};
static int g_gen = 0;

struct Plug { HMODULE m; std::string name, src, shd; uint64_t mt; OpenMWPluginShutdownFn shut; };
static std::vector<Plug> g_plugs;
static std::mutex g_stateMtx;
static std::map<std::string, std::string> g_sharedState;
static HANDLE g_hPlugMap = nullptr;
static std::mutex g_cmdMtx;
static std::map<std::string, OpenMWPluginCmdFn> g_cmdListeners;
static HANDLE g_hPlugCmdMap = nullptr;
static char* g_pPlugCmdMap = nullptr;
static uint32_t g_lastPlugCmdSeq = 0;
static char* g_pPlugMap = nullptr;

static uint64_t Mtime(const std::string& p) {
    WIN32_FILE_ATTRIBUTE_DATA d{};
    return GetFileAttributesExA(p.c_str(), GetFileExInfoStandard, &d) ? (((uint64_t)d.ftLastWriteTime.dwHighDateTime << 32) | d.ftLastWriteTime.dwLowDateTime) : 0;
}
static std::mutex g_logMtx;
static CRITICAL_SECTION g_logCs;
static LONG g_logCsInit = 0;
struct ScopedLogLock {
    ScopedLogLock() {
        if (InterlockedCompareExchange(&g_logCsInit, 1, 0) == 0) { InitializeCriticalSection(&g_logCs); InterlockedExchange(&g_logCsInit, 2); }
        else { while (InterlockedCompareExchange(&g_logCsInit, 2, 2) != 2) SwitchToThread(); }
        EnterCriticalSection(&g_logCs);
    }
    ~ScopedLogLock() { LeaveCriticalSection(&g_logCs); }
};
static void Log(const char* fmt, ...) {
    ScopedLogLock lock;
    std::lock_guard<std::mutex> lk(g_logMtx);
    if (!g_log) return;
    SYSTEMTIME st; GetLocalTime(&st);
    fprintf(g_log, "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list a; va_start(a, fmt); vfprintf(g_log, fmt, a); va_end(a);
    fprintf(g_log, "\n"); fflush(g_log); fflush(g_log);
}
static uintptr_t Scan(const char* pat) {
    if (!g_base || !g_sz || !pat) return 0;
    std::vector<int> b;
    for (const char* p = pat; *p;) {
        while (*p == ' ') p++;
        if (!*p) break;
        if (*p == '?') { b.push_back(-1); while (*p == '?') p++; }
        else b.push_back((int)strtoul(p, const_cast<char**>(&p), 16));
    }
    if (b.empty()) return 0;
    const uint8_t* s = (const uint8_t*)g_base;
    for (size_t i = 0; i + b.size() <= g_sz; ++i) {
        bool ok = true;
        for (size_t j = 0; j < b.size(); ++j) if (b[j] != -1 && s[i + j] != (uint8_t)b[j]) { ok = false; break; }
        if (ok) return g_base + i;
    }
    return 0;
}
static bool NativeHook(uintptr_t target, void* detour, void** outTramp, size_t steal) {
    if (!target || !detour || steal < 14) return false;
    uint8_t* tramp = (uint8_t*)VirtualAlloc(nullptr, steal + 14, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) return false;
    memcpy(tramp, (void*)target, steal);
    tramp[steal] = 0xFF; tramp[steal + 1] = 0x25; *(uint32_t*)(tramp + steal + 2) = 0;
    *(uintptr_t*)(tramp + steal + 6) = target + steal;
    DWORD oldProt = 0;
    if (!VirtualProtect((void*)target, steal, PAGE_EXECUTE_READWRITE, &oldProt)) { VirtualFree(tramp, 0, MEM_RELEASE); return false; }
    uint8_t* dst = (uint8_t*)target;
    dst[0] = 0xFF; dst[1] = 0x25; *(uint32_t*)(dst + 2) = 0;
    *(uintptr_t*)(dst + 6) = (uintptr_t)detour;
    for (size_t i = 14; i < steal; ++i) dst[i] = 0x90;
    VirtualProtect((void*)target, steal, oldProt, &oldProt);
    FlushInstructionCache(GetCurrentProcess(), (void*)target, steal);
    if (outTramp) *outTramp = tramp;
    return true;
}
static bool NativeUnhook(uintptr_t target, void* tramp, size_t steal) {
    if (!target || !tramp || steal < 14) return false;
    DWORD oldProt = 0;
    if (!VirtualProtect((void*)target, steal, PAGE_EXECUTE_READWRITE, &oldProt)) return false;
    memcpy((void*)target, tramp, steal);
    VirtualProtect((void*)target, steal, oldProt, &oldProt);
    FlushInstructionCache(GetCurrentProcess(), (void*)target, steal);
    VirtualFree(tramp, 0, MEM_RELEASE);
    return true;
}
static bool NativeReadMemory(uintptr_t addr, void* outBuf, size_t len) {
    if (!addr || !outBuf || !len) return false;
    MEMORY_BASIC_INFORMATION m{};
    if (!VirtualQuery((LPCVOID)addr, &m, sizeof(m)) || m.State != MEM_COMMIT || (m.Protect & PAGE_NOACCESS)) return false;
    if (addr + len > (uintptr_t)m.BaseAddress + m.RegionSize) return false;
    memcpy(outBuf, (const void*)addr, len);
    return true;
}
static bool NativeWriteMemory(uintptr_t addr, const void* data, size_t len) {
    if (!addr || !data || !len) return false;
    DWORD oldProt = 0;
    if (!VirtualProtect((LPVOID)addr, len, PAGE_EXECUTE_READWRITE, &oldProt)) return false;
    memcpy((void*)addr, data, len);
    VirtualProtect((LPVOID)addr, len, oldProt, &oldProt);
    FlushInstructionCache(GetCurrentProcess(), (LPCVOID)addr, len);
    return true;
}
static void NativeSetSharedState(const char* key, const char* value) {
    if (!key || !*key) return;
    std::lock_guard<std::mutex> lk(g_stateMtx);
    std::string k(key), v(value ? value : "");
    for (char& c : k) if (c == '=' || c == '\r' || c == '\n') c = '_';
    for (char& c : v) if (c == '\r' || c == '\n') c = ' ';
    if (v.empty()) g_sharedState.erase(k); else g_sharedState[k] = v;
    if (!g_hPlugMap) {
        g_hPlugMap = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 4096, "Local\\OpenMW_PluginState");
        if (g_hPlugMap) g_pPlugMap = (char*)MapViewOfFile(g_hPlugMap, FILE_MAP_ALL_ACCESS, 0, 0, 4096);
    }
    if (g_pPlugMap) {
        std::string out;
        for (const auto& kv : g_sharedState) {
            if (out.size() + kv.first.size() + kv.second.size() + 4 >= 4095) break;
            out += kv.first + "=" + kv.second + "\n";
        }
        memcpy(g_pPlugMap, out.c_str(), out.size() + 1);
    }
}
static std::mutex g_evtMtx;
static std::vector<std::string> g_evtRing;
static uint32_t g_evtSeq = 0;
static HANDLE g_hPlugEvtMap = nullptr;
static char* g_pPlugEvtMap = nullptr;

static void NativeEmitLuaEvent(const char* channel, const char* payload) {
    if (!channel || !*channel) return;
    std::lock_guard<std::mutex> lk(g_evtMtx);
    std::string ch(channel), pay(payload ? payload : "");
    for (char& c : ch) if (c == '|' || c == ';' || c == ':' || c == '\r' || c == '\n') c = '_';
    for (char& c : pay) if (c == ';' || c == '\r' || c == '\n') c = ' ';
    char hdr[64]{};
    snprintf(hdr, sizeof(hdr), "%u|%s|", ++g_evtSeq, ch.c_str());
    g_evtRing.emplace_back(std::string(hdr) + pay);
    if (g_evtRing.size() > 16) g_evtRing.erase(g_evtRing.begin());
    if (!g_pPlugEvtMap) {
        if (!g_hPlugEvtMap) g_hPlugEvtMap = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 4096, "Local\\OpenMW_PluginEvent");
        if (g_hPlugEvtMap) g_pPlugEvtMap = (char*)MapViewOfFile(g_hPlugEvtMap, FILE_MAP_ALL_ACCESS, 0, 0, 4096);
    }
    if (g_pPlugEvtMap) {
        std::string out;
        for (const auto& e : g_evtRing) {
            if (out.size() + e.size() + 2 >= 4095) break;
            out += e + "\n";
        }
        memcpy(g_pPlugEvtMap, out.c_str(), out.size() + 1);
    }
}
static void NativeRegisterCmd(const char* channel, OpenMWPluginCmdFn cb) {
    if (!channel || !*channel || !cb) return;
    std::lock_guard<std::mutex> lk(g_cmdMtx);
    g_cmdListeners[channel] = cb;
}
static void NativeUnregisterCmd(const char* channel) {
    if (!channel || !*channel) return;
    std::lock_guard<std::mutex> lk(g_cmdMtx);
    g_cmdListeners.erase(channel);
}
static void PollPluginCommands() {
    if (!g_pPlugCmdMap) {
        if (!g_hPlugCmdMap) g_hPlugCmdMap = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 4096, "Local\\OpenMW_PluginCmd");
        if (g_hPlugCmdMap) g_pPlugCmdMap = (char*)MapViewOfFile(g_hPlugCmdMap, FILE_MAP_ALL_ACCESS, 0, 0, 4096);
    }
    if (!g_pPlugCmdMap || !g_pPlugCmdMap[0]) return;
    char snap[4096]{};
    memcpy(snap, g_pPlugCmdMap, 4095);
    char* p1 = strchr(snap, '|');
    if (!p1) return;
    *p1 = '\0';
    uint32_t seq = (uint32_t)strtoul(snap, nullptr, 10);
    if (!seq || seq == g_lastPlugCmdSeq) return;
    g_lastPlugCmdSeq = seq;
    char* p2 = strchr(p1 + 1, '|');
    if (!p2) return;
    *p2 = '\0';
    std::string ch(p1 + 1), pay(p2 + 1);
    OpenMWPluginCmdFn cb = nullptr;
    {
        std::lock_guard<std::mutex> lk(g_cmdMtx);
        auto it = g_cmdListeners.find(ch);
        if (it != g_cmdListeners.end()) cb = it->second;
    }
    if (cb) cb(ch.c_str(), pay.c_str());
}
static void InitVer() {
    if (g_rv) return;
    char d[MAX_PATH]; GetSystemDirectoryA(d, MAX_PATH); strcat_s(d, "\\version.dll");
    g_rv = LoadLibraryA(d);
}
#define PROXY(n) extern "C" __declspec(dllexport) void* WINAPI proxy_##n(void* a,void* b,void* c,void* d,void* e,void* f){ InitVer(); using F=void*(WINAPI*)(void*,void*,void*,void*,void*,void*); static F fn=(F)(void*)GetProcAddress(g_rv,#n); return fn?fn(a,b,c,d,e,f):nullptr; }
PROXY(GetFileVersionInfoA) PROXY(GetFileVersionInfoByHandle) PROXY(GetFileVersionInfoExA) PROXY(GetFileVersionInfoExW)
PROXY(GetFileVersionInfoSizeA) PROXY(GetFileVersionInfoSizeExA) PROXY(GetFileVersionInfoSizeExW) PROXY(GetFileVersionInfoSizeW)
PROXY(GetFileVersionInfoW) PROXY(VerFindFileA) PROXY(VerFindFileW) PROXY(VerInstallFileA) PROXY(VerInstallFileW)
PROXY(VerLanguageNameA) PROXY(VerLanguageNameW) PROXY(VerQueryValueA) PROXY(VerQueryValueW)

static bool VerifyDllImportsPresent(const std::string& dllPath) {
    FILE* f = fopen(dllPath.c_str(), "rb");
    if (!f) return false;
    IMAGE_DOS_HEADER dos{};
    if (fread(&dos, 1, sizeof(dos), f) != sizeof(dos) || dos.e_magic != IMAGE_DOS_SIGNATURE) { fclose(f); return false; }
    fseek(f, dos.e_lfanew, SEEK_SET);
    IMAGE_NT_HEADERS64 nt{};
    if (fread(&nt, 1, sizeof(nt), f) != sizeof(nt) || nt.Signature != IMAGE_NT_SIGNATURE || nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64) { fclose(f); return false; }
    DWORD impRva = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!impRva) { fclose(f); return true; }
    std::vector<IMAGE_SECTION_HEADER> secs(nt.FileHeader.NumberOfSections);
    if (!secs.empty()) fread(secs.data(), sizeof(IMAGE_SECTION_HEADER), secs.size(), f);
    auto rvaToOff = [&](DWORD rva) -> long {
        for (const auto& s : secs) if (rva >= s.VirtualAddress && rva < s.VirtualAddress + s.Misc.VirtualSize) return (long)(s.PointerToRawData + (rva - s.VirtualAddress));
        return -1;
    };
    long impOff = rvaToOff(impRva);
    if (impOff < 0) { fclose(f); return false; }
    for (size_t idx = 0; idx < 64; ++idx) {
        fseek(f, impOff + (long)(idx * sizeof(IMAGE_IMPORT_DESCRIPTOR)), SEEK_SET);
        IMAGE_IMPORT_DESCRIPTOR desc{};
        if (fread(&desc, 1, sizeof(desc), f) != sizeof(desc) || desc.Name == 0) break;
        long nameOff = rvaToOff(desc.Name);
        if (nameOff < 0) continue;
        fseek(f, nameOff, SEEK_SET);
        char modName[128]{}; fread(modName, 1, sizeof(modName) - 1, f);
        if (_strnicmp(modName, "api-ms-win-crt-", 15) == 0 || _strnicmp(modName, "api-ms-win-core-", 16) == 0 || _strnicmp(modName, "ext-ms-win-", 11) == 0) continue;
        HMODULE hm = LoadLibraryExA(modName, nullptr, LOAD_LIBRARY_AS_DATAFILE);
        if (!hm) { Log("[CSSE:Compat] %s requires missing DLL: %s", dllPath.c_str(), modName); fclose(f); return false; }
        FreeLibrary(hm);
    }
    fclose(f);
    return true;
}

static bool CheckPluginDeps(const char* csvDeps) {
    if (!csvDeps || !*csvDeps) return true;
    const char* p = csvDeps;
    while (*p) {
        while (*p == ' ' || *p == ',') ++p;
        if (!*p) break;
        const char* end = p;
        while (*end && *end != ',') ++end;
        std::string dep(p, end - p);
        while (!dep.empty() && dep.back() == ' ') dep.pop_back();
        if (!dep.empty()) {
            bool found = false;
            for (const auto& pl : g_plugs) {
                if (pl.m && _stricmp(pl.name.c_str(), dep.c_str()) == 0) { found = true; break; }
            }
            if (!found) {
                Log("[CSSE:Query] Missing required dependency: %s", dep.c_str());
                return false;
            }
        }
        p = end;
    }
    return true;
}

static bool LoadShd(const std::string& nm, const std::string& src, const std::string& sdir, const OpenMWPluginAPI& api, Plug& out) {
    uint64_t mt = Mtime(src); if (!mt) return false;
    char shd[MAX_PATH]; snprintf(shd, MAX_PATH, "%s\\%s.%lu.%d.hot.dll", sdir.c_str(), nm.c_str(), GetCurrentProcessId(), ++g_gen);
    if (!VerifyDllImportsPresent(src)) return false;
    if (!CopyFileA(src.c_str(), shd, FALSE)) return false;
    HMODULE m = LoadLibraryA(shd); if (!m) { Log("[CSSE:Load] LoadLibraryA failed for %s (Win32 err=%lu)", nm.c_str(), GetLastError()); DeleteFileA(shd); return false; }
    auto qry = (OpenMWPluginQueryFn)(void*)GetProcAddress(m, "OpenMWPlugin_Query");
    if (qry) {
        CSSEPluginInfo info{};
        if (!qry(&api, &info)) {
            Log("[CSSE:Query] %s declined load during OpenMWPlugin_Query", nm.c_str());
            FreeLibrary(m); DeleteFileA(shd); return false;
        }
        if (info.minSdkVersion > OPENMW_NATIVE_API_VERSION) {
            Log("[CSSE:Query] %s requires SDK v%u (loader is v%u)", nm.c_str(), info.minSdkVersion, OPENMW_NATIVE_API_VERSION);
            FreeLibrary(m); DeleteFileA(shd); return false;
        }
        if (!CheckPluginDeps(info.requiredPlugins)) {
            FreeLibrary(m); DeleteFileA(shd); return false;
        }
        Log("[CSSE:Query] Verified %s v%s by %s (minSDK=%u)",
            info.name ? info.name : nm.c_str(),
            info.version ? info.version : "1.0",
            info.author ? info.author : "unknown",
            info.minSdkVersion);
    }
    auto ini = (OpenMWPluginInitFn)(void*)GetProcAddress(m, "OpenMWPlugin_Init");
    auto sht = (OpenMWPluginShutdownFn)GetProcAddress(m, "OpenMWPlugin_Shutdown");
    if (!ini) { Log("[CSSE:Load] Missing OpenMWPlugin_Init export in %s", nm.c_str()); FreeLibrary(m); DeleteFileA(shd); return false; } if (!ini(&api)) { Log("[CSSE:Load] OpenMWPlugin_Init returned false in %s", nm.c_str()); FreeLibrary(m); DeleteFileA(shd); return false; }
    out = { m, nm, src, shd, mt, sht }; return true;
}
static void UnloadShd(Plug& p) { if (p.shut) p.shut(); if (p.m) FreeLibrary(p.m); if (!p.shd.empty()) DeleteFileA(p.shd.c_str()); p.m = nullptr; }

static std::mutex g_cfgMtx;
static std::string BuildPluginIniPath(const char* pluginName) {
    char mod[MAX_PATH]{};
    GetModuleFileNameA(nullptr, mod, MAX_PATH);
    if (char* sl = strrchr(mod, '\\')) *(sl + 1) = 0;
    std::string safe;
    for (const char* p = pluginName; p && *p; ++p) {
        char c = *p;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-') safe += c;
    }
    if (safe.empty()) safe = "plugin";
    return std::string(mod) + "OpenMW_Plugins\\" + safe + ".ini";
}
static bool NativeGetPluginConfig(const char* pluginName, const char* key, const char* defaultVal, char* outBuf, size_t bufSize) {
    if (!outBuf || bufSize == 0) return false;
    const char* def = defaultVal ? defaultVal : "";
    strncpy(outBuf, def, bufSize - 1); outBuf[bufSize - 1] = 0;
    if (!pluginName || !*pluginName || !key || !*key) return false;
    std::lock_guard<std::mutex> lk(g_cfgMtx);
    FILE* f = fopen(BuildPluginIniPath(pluginName).c_str(), "rb");
    if (!f) return false;
    char line[1024]{};
    std::string prefix = std::string(key) + "=";
    bool found = false;
    while (fgets(line, sizeof(line), f)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n')) line[--len] = 0;
        if (strncmp(line, prefix.c_str(), prefix.size()) == 0) {
            strncpy(outBuf, line + prefix.size(), bufSize - 1); outBuf[bufSize - 1] = 0;
            found = true; break;
        }
    }
    fclose(f);
    return found;
}
static bool NativeSetPluginConfig(const char* pluginName, const char* key, const char* value) {
    if (!pluginName || !*pluginName || !key || !*key) return false;
    std::lock_guard<std::mutex> lk(g_cfgMtx);
    std::string path = BuildPluginIniPath(pluginName);
    std::vector<std::string> lines;
    std::string prefix = std::string(key) + "=";
    std::string entry = prefix + (value ? value : "");
    bool replaced = false;
    if (FILE* f = fopen(path.c_str(), "rb")) {
        char line[1024]{};
        while (fgets(line, sizeof(line), f)) {
            size_t len = strlen(line);
            while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n')) line[--len] = 0;
            if (strncmp(line, prefix.c_str(), prefix.size()) == 0) {
                if (!replaced) { lines.push_back(entry); replaced = true; }
            } else if (len > 0) {
                lines.emplace_back(line);
            }
        }
        fclose(f);
    }
    if (!replaced) lines.push_back(entry);
    FILE* out = fopen(path.c_str(), "wb");
    if (!out) return false;
    for (const auto& l : lines) fprintf(out, "%s\r\n", l.c_str());
    fclose(out);
    return true;
}
static int NativeGetPluginConfigInt(const char* pluginName, const char* key, int defaultVal) {
    char buf[64]{};
    if (!NativeGetPluginConfig(pluginName, key, "", buf, sizeof(buf)) || !buf[0]) return defaultVal;
    char* endp = nullptr;
    long val = strtol(buf, &endp, 10);
    return (endp != buf) ? (int)val : defaultVal;
}
static bool NativeSetPluginConfigInt(const char* pluginName, const char* key, int value) {
    char buf[64]{};
    snprintf(buf, sizeof(buf), "%d", value);
    return NativeSetPluginConfig(pluginName, key, buf);
}
static int NativeIncrementPluginConfigInt(const char* pluginName, const char* key, int delta, int defaultVal) {
    int next = NativeGetPluginConfigInt(pluginName, key, defaultVal) + delta;
    NativeSetPluginConfigInt(pluginName, key, next);
    return next;
}
static void PublishLoadedPlugins() {
    std::string list;
    for (size_t i = 0; i < g_plugs.size(); ++i) {
        if (i) list += ",";
        list += g_plugs[i].name;
    }
    NativeSetSharedState("loadedPlugins", list.c_str());
}
static size_t NativeGetLoadedPluginCount() {
    return g_plugs.size();
}
static bool NativeGetLoadedPluginName(size_t index, char* outBuf, size_t bufSize) {
    if (!outBuf || bufSize == 0) return false;
    outBuf[0] = 0;
    if (index >= g_plugs.size()) return false;
    strncpy(outBuf, g_plugs[index].name.c_str(), bufSize - 1);
    outBuf[bufSize - 1] = 0;
    return true;
}

static std::string g_crashLogPath;
static std::atomic<bool> g_crashReported{false}; static std::atomic<bool> g_detaching{false};
static void ResolveAddrModule(uintptr_t addr, char* outName, size_t nameSz, uintptr_t* outRva) {
    HMODULE hMod = nullptr;
    char modPath[MAX_PATH] = "unknown";
    uintptr_t rva = addr;
    if (addr && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)addr, &hMod) && hMod) {
        GetModuleFileNameA(hMod, modPath, MAX_PATH);
        rva = addr - (uintptr_t)hMod;
    }
    const char* mname = strrchr(modPath, '\\') ? (strrchr(modPath, '\\') + 1) : modPath;
    strncpy(outName, mname, nameSz - 1); outName[nameSz - 1] = 0;
    if (outRva) *outRva = rva;
}
static void WriteRealtimeCrashReport(const char* kind, DWORD code, uintptr_t rip, PCONTEXT ctx) {
    char mname[128]{}; uintptr_t rva = 0;
    ResolveAddrModule(rip, mname, sizeof(mname), &rva);
    void* frames[16]{};
    USHORT nFrames = CaptureStackBackTrace(1, 16, frames, nullptr);
    if (!rip && nFrames > 0) { rip = (uintptr_t)frames[0]; ResolveAddrModule(rip, mname, sizeof(mname), &rva); }
    char rvaStr[32]{}; snprintf(rvaStr, sizeof(rvaStr), "0x%llX", (unsigned long long)rva);
    NativeSetSharedState("lastFaultMod", mname);
    NativeSetSharedState("lastFaultRva", rvaStr);
    Log("[CSSE CrashGuard:%s] Caught 0x%08lX in %s (RVA 0x%llX)", kind, code, mname, (unsigned long long)rva);
    if (!g_crashLogPath.empty()) {
        if (FILE* cf = _fsopen(g_crashLogPath.c_str(), "a", _SH_DENYNO)) {
            SYSTEMTIME st; GetLocalTime(&st);
            fprintf(cf, "\n=== [CSSE CRASH GUARD:%s %04d-%02d-%02d %02d:%02d:%02d] Code=0x%08lX ===\n",
                kind, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, code);
            fprintf(cf, "Fault Module: %s | RIP=0x%llX | RVA=0x%llX\n", mname, (unsigned long long)rip, (unsigned long long)rva);
            if (ctx) {
                fprintf(cf, "RAX=0x%llX RBX=0x%llX RCX=0x%llX RDX=0x%llX RSP=0x%llX\n",
                    (unsigned long long)ctx->Rax, (unsigned long long)ctx->Rbx,
                    (unsigned long long)ctx->Rcx, (unsigned long long)ctx->Rdx,
                    (unsigned long long)ctx->Rsp);
            }
            for (USHORT i = 0; i < nFrames; ++i) {
                char fmod[128]{}; uintptr_t frva = 0;
                ResolveAddrModule((uintptr_t)frames[i], fmod, sizeof(fmod), &frva);
                fprintf(cf, "  #%02u: %s+0x%llX (0x%llX)\n", i, fmod, (unsigned long long)frva, (unsigned long long)(uintptr_t)frames[i]);
            }
            fflush(cf); fclose(cf);
        }
        }
}
static LONG CALLBACK NativeVehHandler(PEXCEPTION_POINTERS ep) {
    if (!ep || !ep->ExceptionRecord || !ep->ContextRecord) return EXCEPTION_CONTINUE_SEARCH;
    DWORD code = ep->ExceptionRecord->ExceptionCode;
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION &&
        code != EXCEPTION_INT_DIVIDE_BY_ZERO && code != EXCEPTION_STACK_OVERFLOW) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    WriteRealtimeCrashReport("VEH", code, (uintptr_t)ep->ContextRecord->Rip, ep->ContextRecord);
    return EXCEPTION_CONTINUE_SEARCH;
}
static LONG WINAPI NativeUnhandledFilter(PEXCEPTION_POINTERS ep) {
    DWORD code = (ep && ep->ExceptionRecord) ? ep->ExceptionRecord->ExceptionCode : 0xE0000001;
    uintptr_t rip = (ep && ep->ContextRecord) ? (uintptr_t)ep->ContextRecord->Rip : 0;
    WriteRealtimeCrashReport("SEH", code, rip, ep ? ep->ContextRecord : nullptr);
    return EXCEPTION_CONTINUE_SEARCH;
}
static void NativeTerminateHandler() { typedef BOOLEAN (WINAPI *RtlShutdownFn)(); static auto pRtlShut = (RtlShutdownFn)(void*)GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlDllShutdownInProgress"); if (g_detaching.load() || (pRtlShut && pRtlShut())) std::_Exit(0);
    WriteRealtimeCrashReport("TERMINATE", 0xE06D7363, 0, nullptr);
    std::_Exit(3);
}
static void NativeSigAbrtHandler(int) { typedef BOOLEAN (WINAPI *RtlShutdownFn)(); static auto pRtlShut = (RtlShutdownFn)(void*)GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlDllShutdownInProgress"); if (g_detaching.load() || (pRtlShut && pRtlShut())) std::_Exit(0);
    WriteRealtimeCrashReport("SIGABRT", 0x40000015, 0, nullptr);
    std::_Exit(3);
}


typedef void (*OpenMWNativeCallFn)(const char* arg, char* outBuf, size_t bufSize);
static std::mutex g_fnMtx;
static std::map<std::string, OpenMWNativeCallFn> g_nativeFuncs;

static std::set<uintptr_t> g_allowedRvas;

static bool IsExecutableRva(uintptr_t rva) {
    if (!g_base || !rva || rva >= g_sz) return false;
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(g_base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        uintptr_t start = sec[i].VirtualAddress;
        uintptr_t span = sec[i].Misc.VirtualSize ? sec[i].Misc.VirtualSize : sec[i].SizeOfRawData;
        if (rva >= start && rva < (start + span)) {
            return (sec[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
        }
    }
    return false;
}

static bool NativeRegisterAllowedRva(uintptr_t rva) {
    if (!IsExecutableRva(rva)) return false;
    std::lock_guard<std::mutex> lk(g_fnMtx);
    g_allowedRvas.insert(rva);
    return true;
}

static bool IsRvaAllowed(uintptr_t rva) {
    std::lock_guard<std::mutex> lk(g_fnMtx);
    return g_allowedRvas.find(rva) != g_allowedRvas.end();
}

static uintptr_t NativeResolveAddress(const char* symbolName, const char* idaPattern) {
    if (!symbolName || !*symbolName) return 0;
    char mod[MAX_PATH]{}; GetModuleFileNameA(nullptr, mod, MAX_PATH);
    if (char* sl = strrchr(mod, '\\')) *(sl + 1) = 0;
    std::string dbPath = std::string(mod) + "OpenMW_Plugins\\OpenMW_AddressDB.ini";
    char key[160]{}, patKey[160]{}, iniPat[384]{};
    snprintf(key, sizeof(key), "%zu_%s=", g_sz, symbolName);
    snprintf(patKey, sizeof(patKey), "pattern_%s=", symbolName);
    if (FILE* f = fopen(dbPath.c_str(), "rb")) {
        char line[512]{};
        while (fgets(line, sizeof(line), f)) {
            size_t len = strlen(line);
            while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n')) line[--len] = 0;
            if (strncmp(line, key, strlen(key)) == 0) {
                uintptr_t rva = (uintptr_t)strtoull(line + strlen(key), nullptr, 16);
                fclose(f);
                if (rva && IsExecutableRva(rva)) NativeRegisterAllowedRva(rva);
                return rva ? (g_base + rva) : 0;
            }
            if (strncmp(line, patKey, strlen(patKey)) == 0) {
                snprintf(iniPat, sizeof(iniPat), "%s", line + strlen(patKey));
            }
        }
        fclose(f);
    }
    const char* usePat = (idaPattern && *idaPattern) ? idaPattern : iniPat;
    uintptr_t addr = (usePat && *usePat) ? Scan(usePat) : 0;
    if (addr > g_base) {
        NativeRegisterAllowedRva(addr - g_base);
        if (FILE* f = fopen(dbPath.c_str(), "ab")) {
            fprintf(f, "%s0x%llX\n", key, (unsigned long long)(addr - g_base));
            fclose(f);
        }
    }
    return addr;
}

static bool NativeInvokeRva(uintptr_t rva, const char* sig, const uint64_t* args, uint64_t* outRet) {
    if (!IsExecutableRva(rva) || !IsRvaAllowed(rva) || !sig || !*sig) return false;
    uintptr_t fnAddr = g_base + rva;
    char retType = sig[0];
    const char* p = sig + 1;
    size_t n = strlen(p);
    if (n > 4) return false;
    uint64_t a0 = (n > 0 && args) ? args[0] : 0;
    uint64_t a1 = (n > 1 && args) ? args[1] : 0;
    uint64_t a2 = (n > 2 && args) ? args[2] : 0;
    uint64_t a3 = (n > 3 && args) ? args[3] : 0;
    double d0 = 0.0, d1 = 0.0, d2 = 0.0, d3 = 0.0;
    memcpy(&d0, &a0, sizeof(double)); memcpy(&d1, &a1, sizeof(double));
    memcpy(&d2, &a2, sizeof(double)); memcpy(&d3, &a3, sizeof(double));
    uint64_t ret = 0;
    if (retType == 'f') {
        double dr = 0.0;
        if (strcmp(p, "") == 0) dr = reinterpret_cast<double(*)()>(fnAddr)();
        else if (strcmp(p, "f") == 0) dr = reinterpret_cast<double(*)(double)>(fnAddr)(d0);
        else if (strcmp(p, "ff") == 0) dr = reinterpret_cast<double(*)(double, double)>(fnAddr)(d0, d1);
        else if (strcmp(p, "i") == 0) dr = reinterpret_cast<double(*)(uint64_t)>(fnAddr)(a0);
        else if (strcmp(p, "ff") == 0) dr = reinterpret_cast<double(*)(double, double)>(fnAddr)(d0, d1);
        else if (strcmp(p, "i") == 0) dr = reinterpret_cast<double(*)(uint64_t)>(fnAddr)(a0);
        else if (strcmp(p, "if") == 0) dr = reinterpret_cast<double(*)(uint64_t, double)>(fnAddr)(a0, d1);
        else return false;
        memcpy(&ret, &dr, sizeof(double));
    } else if (retType == 'i' || retType == 'v') {
        if (strcmp(p, "") == 0) ret = reinterpret_cast<uint64_t(*)()>(fnAddr)();
        else if (strcmp(p, "i") == 0 || strcmp(p, "s") == 0) ret = reinterpret_cast<uint64_t(*)(uint64_t)>(fnAddr)(a0);
        else if (strcmp(p, "ii") == 0 || strcmp(p, "is") == 0 || strcmp(p, "si") == 0 || strcmp(p, "ss") == 0) ret = reinterpret_cast<uint64_t(*)(uint64_t, uint64_t)>(fnAddr)(a0, a1);
        else if (strcmp(p, "iii") == 0 || strcmp(p, "iis") == 0 || strcmp(p, "isi") == 0) ret = reinterpret_cast<uint64_t(*)(uint64_t, uint64_t, uint64_t)>(fnAddr)(a0, a1, a2);
        else if (strcmp(p, "iiii") == 0) ret = reinterpret_cast<uint64_t(*)(uint64_t, uint64_t, uint64_t, uint64_t)>(fnAddr)(a0, a1, a2, a3);
        else if (strcmp(p, "if") == 0) ret = reinterpret_cast<uint64_t(*)(uint64_t, double)>(fnAddr)(a0, d1);
        else if (strcmp(p, "iff") == 0) ret = reinterpret_cast<uint64_t(*)(uint64_t, double, double)>(fnAddr)(a0, d1, d2);
        else if (strcmp(p, "f") == 0) ret = reinterpret_cast<uint64_t(*)(double)>(fnAddr)(d0);
        else return false;
        if (retType == 'v') ret = 0;
    } else return false;
    if (outRet) *outRet = ret;
    return true;
}

static void OnScanPatternCmd(const char*, const char* pay) {
    if (!pay) return;
    const char* bar = strchr(pay, '|');
    std::string sym = bar ? std::string(pay, bar - pay) : std::string(pay);
    const char* pat = bar ? (bar + 1) : "";
    uintptr_t addr = NativeResolveAddress(sym.c_str(), pat);
    char buf[64]{};
    if (addr > g_base) snprintf(buf, sizeof(buf), "0x%llX", (unsigned long long)(addr - g_base));
    else snprintf(buf, sizeof(buf), "0x0");
    NativeSetSharedState(("addr_" + sym).c_str(), buf);
    NativeSetSharedState("lastAddrScan", (sym + "=" + buf).c_str());
    NativeEmitLuaEvent("address_resolved", (sym + "|" + buf).c_str());
}

static void OnInvokeRvaCmd(const char*, const char* pay) {
    if (!pay) return;
    std::vector<std::string> parts;
    const char* cur = pay;
    while (true) {
        const char* bar = strchr(cur, '|');
        if (!bar) { parts.emplace_back(cur); break; }
        parts.emplace_back(cur, bar - cur);
        cur = bar + 1;
    }
    if (parts.size() < 2) return;
    uintptr_t rva = (uintptr_t)strtoull(parts[0].c_str(), nullptr, 16);
    const std::string& sig = parts[1];
    uint64_t args[4]{};
    std::string strHolders[4];
    for (size_t i = 0; i < 4 && (i + 2) < parts.size() && (i + 1) < sig.size(); ++i) {
        char pt = sig[i + 1];
        if (pt == 'f') {
            double dv = strtod(parts[i + 2].c_str(), nullptr);
            memcpy(&args[i], &dv, sizeof(double));
        } else if (pt == 's') {
            strHolders[i] = parts[i + 2];
            args[i] = reinterpret_cast<uint64_t>(strHolders[i].c_str());
        } else {
            args[i] = strtoull(parts[i + 2].c_str(), nullptr, 0);
        }
    }
    uint64_t outRet = 0;
    char res[128] = "ERR: unallowed/non-exec RVA or invalid sig";
    if (NativeInvokeRva(rva, sig.c_str(), args, &outRet)) {
        if (sig[0] == 'f') {
            double dv = 0.0; memcpy(&dv, &outRet, sizeof(double));
            snprintf(res, sizeof(res), "%.6g", dv);
        } else {
            snprintf(res, sizeof(res), "0x%llX", (unsigned long long)outRet);
        }
    }
    NativeSetSharedState("lastRvaInvoke", res);
    NativeEmitLuaEvent("rva_invoked", (parts[0] + "|" + res).c_str());
}

static bool NativeRegisterNativeFunction(const char* funcName, OpenMWNativeCallFn fn) {
    if (!funcName || !*funcName || !fn) return false;
    std::lock_guard<std::mutex> lk(g_fnMtx);
    g_nativeFuncs[funcName] = fn;
    return true;
}

static bool NativeInvokeNativeFunction(const char* funcName, const char* arg, char* outBuf, size_t bufSize) {
    if (!funcName || !*funcName) return false;
    OpenMWNativeCallFn fn = nullptr;
    {
        std::lock_guard<std::mutex> lk(g_fnMtx);
        auto it = g_nativeFuncs.find(funcName);
        if (it != g_nativeFuncs.end()) fn = it->second;
    }
    if (!fn) {
        if (outBuf && bufSize > 0) snprintf(outBuf, bufSize, "ERR: unknown native function");
        return false;
    }
    if (outBuf && bufSize > 0) outBuf[0] = 0;
    fn(arg ? arg : "", outBuf, bufSize);
    return true;
}

static bool IsReadableAddress(const void* ptr, size_t bytes) {
    if (!ptr || bytes == 0) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(ptr, &mbi, sizeof(mbi)) != sizeof(mbi)) return false;
    if (mbi.State != MEM_COMMIT) return false;
    DWORD prot = mbi.Protect & 0xFF;
    bool readable = (prot == PAGE_READONLY || prot == PAGE_READWRITE ||
                     prot == PAGE_EXECUTE_READ || prot == PAGE_EXECUTE_READWRITE ||
                     prot == PAGE_WRITECOPY || prot == PAGE_EXECUTE_WRITECOPY);
    if (!readable || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
    uintptr_t start = reinterpret_cast<uintptr_t>(ptr);
    uintptr_t end = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    return (start + bytes) <= end;
}

static bool NativeHookVTable(void** vtable, size_t slotIndex, void* detourFn, void** outOrigFn) {
    if (!vtable || !detourFn || slotIndex > 1024) return false;
    void** slotAddr = &vtable[slotIndex];
    if (!IsReadableAddress(slotAddr, sizeof(void*))) return false;
    DWORD oldProt = 0;
    if (!VirtualProtect(slotAddr, sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProt)) return false;
    if (outOrigFn) *outOrigFn = *slotAddr;
    *slotAddr = detourFn;
    DWORD tmp = 0;
    VirtualProtect(slotAddr, sizeof(void*), oldProt, &tmp);
    FlushInstructionCache(GetCurrentProcess(), slotAddr, sizeof(void*));
    return true;
}

static std::string GetHostDir() {
    char p[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, p, MAX_PATH);
    std::string s(p);
    size_t sl = s.find_last_of("\\/");
    return (sl != std::string::npos) ? s.substr(0, sl) : ".";
}

static bool IsValidFourCC(const char* fourcc) {
    if (!fourcc) return false;
    for (int i = 0; i < 4; ++i) {
        char c = fourcc[i];
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        if (!ok) return false;
    }
    return fourcc[4] == '\0';
}

static std::string SanitizeSaveSlot(const char* slot) {
    std::string out;
    if (!slot) return "default";
    for (const char* p = slot; *p && out.size() < 64; ++p) {
        char c = *p;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-') out.push_back(c);
        else out.push_back('_');
    }
    return out.empty() ? "default" : out;
}

static bool NativeWriteCoSaveRecord(const char* saveSlot, const char* fourcc, const void* data, size_t len) {
    if (!IsValidFourCC(fourcc) || (!data && len > 0) || len > (1024 * 1024)) return false;
    std::string dir = GetHostDir() + "\\OpenMW_Plugins\\cosaves";
    CreateDirectoryA((GetHostDir() + "\\OpenMW_Plugins").c_str(), nullptr);
    CreateDirectoryA(dir.c_str(), nullptr);
    std::string finalPath = dir + "\\" + SanitizeSaveSlot(saveSlot) + "_" + std::string(fourcc, 4) + ".chitcosave";
    std::string tmpPath = finalPath + ".tmp";
    FILE* f = fopen(tmpPath.c_str(), "wb");
    if (!f) return false;
    const char magic[8] = {'C','H','I','T','C','S','V','1'};
    uint32_t sz = static_cast<uint32_t>(len);
    bool ok = (fwrite(magic, 1, 8, f) == 8) && (fwrite(fourcc, 1, 4, f) == 4) &&
              (fwrite(&sz, sizeof(sz), 1, f) == 1) && (len == 0 || fwrite(data, 1, len, f) == len);
    fclose(f);
    if (!ok) { DeleteFileA(tmpPath.c_str()); return false; }
    if (!MoveFileExA(tmpPath.c_str(), finalPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileA(tmpPath.c_str());
        return false;
    }
    return true;
}

static size_t NativeReadCoSaveRecord(const char* saveSlot, const char* fourcc, void* outBuf, size_t bufSize) {
    if (!IsValidFourCC(fourcc)) return 0;
    std::string path = GetHostDir() + "\\OpenMW_Plugins\\cosaves\\" + SanitizeSaveSlot(saveSlot) + "_" + std::string(fourcc, 4) + ".chitcosave";
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return 0;
    char hdr[12] = {};
    uint32_t sz = 0;
    if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "CHITCSV1", 8) != 0 || memcmp(hdr + 8, fourcc, 4) != 0 ||
        fread(&sz, sizeof(sz), 1, f) != 1 || sz > (1024 * 1024)) {
        fclose(f);
        return 0;
    }
    if (!outBuf || bufSize == 0) { fclose(f); return sz; }
    size_t toRead = (sz < bufSize) ? sz : bufSize;
    size_t got = (toRead > 0) ? fread(outBuf, 1, toRead, f) : 0;
    fclose(f);
    return got;
}

static std::mutex g_csseMtx;
static std::map<std::string, std::vector<CSSEMessageCallback>> g_msgListeners;
static std::map<std::string, std::vector<CSSEGameEventCallback>> g_gameEventListeners;
static std::map<std::string, void*> g_sharedInterfaces;

static bool NativeRegisterMessageListener(const char* pluginName, CSSEMessageCallback callback) {
    if (!pluginName || !*pluginName || !callback) return false;
    std::lock_guard<std::mutex> lk(g_csseMtx);
    g_msgListeners[pluginName].push_back(callback);
    return true;
}

static bool NativeSendPluginMessage(const char* sender, const char* targetPlugin, uint32_t type, const void* data, size_t dataLen) {
    if (!targetPlugin || !*targetPlugin) return false;
    std::vector<CSSEMessageCallback> targets;
    {
        std::lock_guard<std::mutex> lk(g_csseMtx);
        if (strcmp(targetPlugin, "*") == 0) {
            for (const auto& kv : g_msgListeners) {
                for (auto cb : kv.second) targets.push_back(cb);
            }
        } else {
            auto it = g_msgListeners.find(targetPlugin);
            if (it != g_msgListeners.end()) targets = it->second;
            auto wild = g_msgListeners.find("*");
            if (wild != g_msgListeners.end()) {
                for (auto cb : wild->second) targets.push_back(cb);
            }
        }
    }
    if (targets.empty()) return false;
    CSSEMessage msg{ sender ? sender : "CSSE", type, data, dataLen };
    for (auto cb : targets) { if (cb) cb(&msg); }
    return true;
}

static bool NativeRegisterGameEventListener(const char* eventName, CSSEGameEventCallback callback) {
    if (!eventName || !*eventName || !callback) return false;
    std::lock_guard<std::mutex> lk(g_csseMtx);
    g_gameEventListeners[eventName].push_back(callback);
    return true;
}

static void NativeDispatchGameEvent(const char* eventName, const char* sourceId, const char* targetId, const char* extra, double value) {
    if (!eventName || !*eventName) return;
    std::vector<CSSEGameEventCallback> cbs;
    {
        std::lock_guard<std::mutex> lk(g_csseMtx);
        auto it = g_gameEventListeners.find(eventName);
        if (it != g_gameEventListeners.end()) cbs = it->second;
        auto wild = g_gameEventListeners.find("*");
        if (wild != g_gameEventListeners.end()) {
            for (auto cb : wild->second) cbs.push_back(cb);
        }
    }
    if (cbs.empty()) return;
    CSSEGameEvent ev{ eventName, sourceId ? sourceId : "", targetId ? targetId : "", extra ? extra : "", value };
    for (auto cb : cbs) { if (cb) cb(&ev); }
}

static bool NativeExposeSharedInterface(const char* interfaceName, void* ifacePtr) {
    if (!interfaceName || !*interfaceName || !ifacePtr) return false;
    std::lock_guard<std::mutex> lk(g_csseMtx);
    g_sharedInterfaces[interfaceName] = ifacePtr;
    return true;
}

static void* NativeQuerySharedInterface(const char* interfaceName) {
    if (!interfaceName || !*interfaceName) return nullptr;
    std::lock_guard<std::mutex> lk(g_csseMtx);
    auto it = g_sharedInterfaces.find(interfaceName);
    return (it != g_sharedInterfaces.end()) ? it->second : nullptr;
}

static bool NativeIsPluginLoaded(const char* pluginName) {
    if (!pluginName || !*pluginName) return false;
    size_t cnt = NativeGetLoadedPluginCount();
    char buf[260] = {};
    for (size_t i = 0; i < cnt; ++i) {
        if (NativeGetLoadedPluginName(i, buf, sizeof(buf)) && _stricmp(buf, pluginName) == 0) return true;
    }
    return false;
}

static void OnGameEventCmd(const char*, const char* pay) {
    if (!pay || !*pay) return;
    std::vector<std::string> p;
    const char* cur = pay;
    while (true) {
        const char* bar = strchr(cur, '|');
        if (!bar) { p.emplace_back(cur); break; }
        p.emplace_back(cur, bar - cur);
        cur = bar + 1;
    }
    if (p.empty() || p[0].empty()) return;
    const char* src = (p.size() > 1) ? p[1].c_str() : "";
    const char* tgt = (p.size() > 2) ? p[2].c_str() : "";
    const char* ext = (p.size() > 3) ? p[3].c_str() : "";
    double val = (p.size() > 4) ? std::atof(p[4].c_str()) : 0.0;
    if (p[0] == "OnGameSaved") NativeSendPluginMessage("CSSE", "*", CSSE_MSG_SAVE_GAME, ext, strlen(ext));
    else if (p[0] == "OnGameLoaded") NativeSendPluginMessage("CSSE", "*", CSSE_MSG_LOAD_GAME, ext, strlen(ext));
    NativeDispatchGameEvent(p[0].c_str(), src, tgt, ext, val);
}

struct CSSEConsoleEntry { std::string help; CSSEConsoleCmdCallback cb; };
static std::map<std::string, CSSEConsoleEntry> g_consoleCmds;

static bool NativeRegisterConsoleCommand(const char* cmdName, const char* helpText, CSSEConsoleCmdCallback callback) {
    if (!cmdName || !*cmdName || !callback) return false;
    std::string key;
    for (const char* p = cmdName; *p; ++p) key.push_back(static_cast<char>(tolower(static_cast<unsigned char>(*p))));
    std::lock_guard<std::mutex> lk(g_csseMtx);
    g_consoleCmds[key] = CSSEConsoleEntry{ helpText ? helpText : "", callback };
    return true;
}

static bool NativeExecuteConsoleCommand(const char* cmdLine, char* outReply, size_t replySize) {
    if (outReply && replySize > 0) outReply[0] = 0;
    if (!cmdLine || !*cmdLine) return false;
    while (*cmdLine == ' ') ++cmdLine;
    const char* sp = strchr(cmdLine, ' ');
    std::string rawCmd = sp ? std::string(cmdLine, sp - cmdLine) : std::string(cmdLine);
    const char* args = sp ? (sp + 1) : "";
    while (*args == ' ') ++args;
    std::string key;
    for (char c : rawCmd) key.push_back(static_cast<char>(tolower(static_cast<unsigned char>(c))));
    CSSEConsoleCmdCallback cb = nullptr;
    {
        std::lock_guard<std::mutex> lk(g_csseMtx);
        auto it = g_consoleCmds.find(key);
        if (it != g_consoleCmds.end()) cb = it->second.cb;
    }
    if (!cb) {
        if (outReply && replySize > 0) snprintf(outReply, replySize, "ERR: unknown CSSE command '%s'", rawCmd.c_str());
        return false;
    }
    cb(args, outReply, replySize);
    return true;
}

static void BuiltinCmd_CsseVer(const char*, char* outReply, size_t replySize) {
    snprintf(outReply, replySize, "CSSE (ChitScript Script Extender) SDK v%u | Plugins=%zu",
             OPENMW_NATIVE_API_VERSION, NativeGetLoadedPluginCount());
}

static void BuiltinCmd_CsseHelp(const char*, char* outReply, size_t replySize) {
    std::lock_guard<std::mutex> lk(g_csseMtx);
    std::string list = "CSSE Commands:";
    for (const auto& kv : g_consoleCmds) {
        list += " " + kv.first;
    }
    snprintf(outReply, replySize, "%s", list.c_str());
}

static CSSEPlayerSnapshot g_playerSnap{ 100.0, 100.0, 100.0, 100.0, 100.0, 100.0, 12.0, true, "Seyda Neen", "" };
struct MainThreadTask { CSSEMainThreadTaskFn fn; void* userData; };
static std::queue<MainThreadTask> g_mainTasks;

static bool NativeGetPlayerSnapshot(CSSEPlayerSnapshot* outSnap) {
    if (!outSnap) return false;
    std::lock_guard<std::mutex> lk(g_csseMtx);
    *outSnap = g_playerSnap;
    return true;
}

static bool NativeModActorVital(const char* actorId, const char* vitalName, double delta) {
    if (!vitalName || !*vitalName) return false;
    char buf[256]{};
    snprintf(buf, sizeof(buf), "%s|%s|%.3f", (actorId && *actorId) ? actorId : "player", vitalName, delta);
    NativeEmitLuaEvent("csse_mod_vital", buf);
    return true;
}

static bool NativeGiveItem(const char* actorId, const char* recordId, int count) {
    if (!recordId || !*recordId || count == 0) return false;
    char buf[256]{};
    snprintf(buf, sizeof(buf), "%s|%s|%d", (actorId && *actorId) ? actorId : "player", recordId, count);
    NativeEmitLuaEvent("csse_give_item", buf);
    return true;
}

static bool NativeCastSpell(const char* casterId, const char* spellId, const char* targetId) {
    if (!spellId || !*spellId) return false;
    char buf[256]{};
    snprintf(buf, sizeof(buf), "%s|%s|%s", (casterId && *casterId) ? casterId : "player", spellId, (targetId && *targetId) ? targetId : "target");
    NativeEmitLuaEvent("csse_cast_spell", buf);
    return true;
}

static bool NativeSetGameWeather(const char* weatherId) {
    if (!weatherId || !*weatherId) return false;
    NativeEmitLuaEvent("csse_set_weather", weatherId);
    return true;
}

static bool NativeSetTimeScale(double scale) {
    if (scale < 0.0 || scale > 1000.0) return false;
    char buf[64]{};
    snprintf(buf, sizeof(buf), "%.3f", scale);
    NativeEmitLuaEvent("csse_set_timescale", buf);
    return true;
}

static bool NativeQueueMainThreadTask(CSSEMainThreadTaskFn taskFn, void* userData) {
    if (!taskFn) return false;
    std::lock_guard<std::mutex> lk(g_csseMtx);
    if (g_mainTasks.size() >= 256) return false;
    g_mainTasks.push(MainThreadTask{ taskFn, userData });
    return true;
}

static void OnPlayerSnapCmd(const char*, const char* pay) {
    if (!pay || !*pay) return;
    std::vector<std::string> p;
    const char* cur = pay;
    while (true) {
        const char* bar = strchr(cur, '|');
        if (!bar) { p.emplace_back(cur); break; }
        p.emplace_back(cur, bar - cur);
        cur = bar + 1;
    }
    if (p.size() < 8) return;
    std::lock_guard<std::mutex> lk(g_csseMtx);
    g_playerSnap.health = std::atof(p[0].c_str());
    g_playerSnap.maxHealth = std::atof(p[1].c_str());
    g_playerSnap.magicka = std::atof(p[2].c_str());
    g_playerSnap.maxMagicka = std::atof(p[3].c_str());
    g_playerSnap.fatigue = std::atof(p[4].c_str());
    g_playerSnap.maxFatigue = std::atof(p[5].c_str());
    g_playerSnap.gameHour = std::atof(p[6].c_str());
    g_playerSnap.isExterior = (p[7] == "1");
    if (p.size() > 8) snprintf(g_playerSnap.cellName, sizeof(g_playerSnap.cellName), "%s", p[8].c_str());
    if (p.size() > 9) snprintf(g_playerSnap.equippedWeapon, sizeof(g_playerSnap.equippedWeapon), "%s", p[9].c_str());
}

static void OnDrainTasksCmd(const char*, const char*) {
    std::vector<MainThreadTask> batch;
    {
        std::lock_guard<std::mutex> lk(g_csseMtx);
        while (!g_mainTasks.empty()) {
            batch.push_back(g_mainTasks.front());
            g_mainTasks.pop();
        }
    }
    for (const auto& t : batch) { if (t.fn) t.fn(t.userData); }
}

struct AsyncJob { std::string taskId, fnName, arg; };
static std::mutex g_asyncMtx;
static std::condition_variable g_asyncCv;
static std::queue<AsyncJob> g_asyncQueue;
static void AsyncWorkerLoop();
static HANDLE g_hAsyncThread = nullptr;
static DWORD WINAPI AsyncWorkerThreadProc(LPVOID) { AsyncWorkerLoop(); return 0; }

static void AsyncWorkerLoop() {
    while (true) {
        AsyncJob job;
        {
            std::unique_lock<std::mutex> lk(g_asyncMtx);
            g_asyncCv.wait(lk, [] { return !g_alive.load() || !g_asyncQueue.empty(); });
            if (!g_alive.load() && g_asyncQueue.empty()) break;
            job = std::move(g_asyncQueue.front());
            g_asyncQueue.pop();
        }
        OpenMWNativeCallFn fn = nullptr;
        {
            std::lock_guard<std::mutex> lk(g_fnMtx);
            auto it = g_nativeFuncs.find(job.fnName);
            if (it != g_nativeFuncs.end()) fn = it->second;
        }
        char res[512] = "ERR: unknown native function";
        if (fn) { res[0] = 0; fn(job.arg.c_str(), res, sizeof(res)); }
        NativeSetSharedState(("async_" + job.taskId).c_str(), res);
        NativeSetSharedState("lastAsyncResult", (job.taskId + "=" + res).c_str());
        NativeEmitLuaEvent("async_task_done", (job.taskId + "|" + res).c_str());
    }
}

static bool NativeSubmitAsyncTask(const char* taskId, const char* funcName, const char* arg) {
    if (!taskId || !*taskId || !funcName || !*funcName) return false;
    {
        std::lock_guard<std::mutex> lk(g_asyncMtx);
        if (g_asyncQueue.size() >= 64) return false;
        g_asyncQueue.push(AsyncJob{ taskId, funcName, arg ? arg : "" });
    }
    g_asyncCv.notify_one();
    return true;
}

static void OnSubmitAsyncCmd(const char*, const char* pay) {
    if (!pay) return;
    const char* b1 = strchr(pay, '|');
    if (!b1) return;
    std::string taskId(pay, b1 - pay);
    const char* rest = b1 + 1;
    const char* b2 = strchr(rest, '|');
    std::string fnName = b2 ? std::string(rest, b2 - rest) : std::string(rest);
    const char* arg = b2 ? (b2 + 1) : "";
    if (!NativeSubmitAsyncTask(taskId.c_str(), fnName.c_str(), arg)) {
        NativeSetSharedState(("async_" + taskId).c_str(), "ERR: async queue full or invalid");
    }
}

static void PublishCsseRegistry() {
    char vbuf[16]{}; snprintf(vbuf, sizeof(vbuf), "%u", OPENMW_NATIVE_API_VERSION);
    NativeSetSharedState("csse_sdk_ver", vbuf);
    {
        std::lock_guard<std::mutex> lk(g_fnMtx);
        std::string fns;
        for (const auto& kv : g_nativeFuncs) { if (!fns.empty()) fns += ","; fns += kv.first; }
        NativeSetSharedState("csse_native_funcs", fns.empty() ? "(none)" : fns.c_str());
    }
    {
        std::lock_guard<std::mutex> lk(g_csseMtx);
        std::string cmds, ifaces;
        for (const auto& kv : g_consoleCmds) { if (!cmds.empty()) cmds += ","; cmds += kv.first; }
        for (const auto& kv : g_sharedInterfaces) { if (!ifaces.empty()) ifaces += ","; ifaces += kv.first; }
        NativeSetSharedState("csse_console_cmds", cmds.empty() ? "(none)" : cmds.c_str());
        NativeSetSharedState("csse_shared_ifaces", ifaces.empty() ? "(none)" : ifaces.c_str());
    }
}

static void OnCallNativeCmd(const char*, const char* pay) {
    if (!pay) return;
    const char* bar = strchr(pay, '|');
    std::string fnName = bar ? std::string(pay, bar - pay) : std::string(pay);
    const char* arg = bar ? (bar + 1) : "";
    OpenMWNativeCallFn fn = nullptr;
    {
        std::lock_guard<std::mutex> lk(g_fnMtx);
        auto it = g_nativeFuncs.find(fnName);
        if (it != g_nativeFuncs.end()) fn = it->second;
    }
    char res[512] = "ERR: unknown native function";
    if (fn) { res[0] = 0; fn(arg, res, sizeof(res)); }
    NativeSetSharedState(("ncall_" + fnName).c_str(), res);
    NativeSetSharedState("lastNativeCall", (fnName + "=" + res).c_str());
    NativeEmitLuaEvent("native_call_ret", (fnName + "|" + res).c_str());
}

static DWORD WINAPI Loader(LPVOID) {
    Sleep(350);
    char ex[MAX_PATH]; GetModuleFileNameA(nullptr, ex, MAX_PATH);
    std::string dir(ex); dir = dir.substr(0, dir.find_last_of("\\/"));
    g_crashLogPath = dir + "\\OpenMW_CrashGuard.log";
    if (FILE* pf = _fsopen(g_crashLogPath.c_str(), "r", _SH_DENYNO)) {
        char line[256]{}, lastFault[160]{};
        while (fgets(line, sizeof(line), pf)) {
            if (strncmp(line, "Fault Module:", 13) == 0) {
                snprintf(lastFault, sizeof(lastFault), "%s", line + 14);
                while (strlen(lastFault) > 0 && (lastFault[strlen(lastFault)-1] == '\r' || lastFault[strlen(lastFault)-1] == '\n')) lastFault[strlen(lastFault)-1] = 0;
            }
        }
        fclose(pf);
        std::string prevLog = dir + "\\OpenMW_CrashGuard.prev.log";
        DeleteFileA(prevLog.c_str());
        MoveFileA(g_crashLogPath.c_str(), prevLog.c_str());
        if (lastFault[0]) NativeSetSharedState("prevCrashInfo", lastFault);
    }
    MODULEINFO mi0{}; if (GetModuleInformation(GetCurrentProcess(), GetModuleHandleA(nullptr), &mi0, sizeof(mi0)) && mi0.SizeOfImage < 8388608) return 0; AddVectoredExceptionHandler(1, NativeVehHandler);
    SetUnhandledExceptionFilter(NativeUnhandledFilter);
    std::set_terminate(NativeTerminateHandler);
    std::signal(SIGABRT, NativeSigAbrtHandler); static HANDLE s_logMtx = CreateMutexA(nullptr, FALSE, "Local\\OpenMW_NativeLoader_LogMtx"); (void)s_logMtx; bool isFirst = (GetLastError() != ERROR_ALREADY_EXISTS); g_log = _fsopen((dir + "\\OpenMW_NativeLoader.log").c_str(), isFirst ? "w" : "a", _SH_DENYNO);
    MODULEINFO mi{};
    if (GetModuleInformation(GetCurrentProcess(), GetModuleHandleA(nullptr), &mi, sizeof(mi))) { g_base = (uintptr_t)mi.lpBaseOfDll; g_sz = mi.SizeOfImage; }
    Log("=== OpenMW Native Plugin Loader v0.3-wip (Hot-Reload) ===");
    Log("Host: %s (Base: 0x%llX, Size: %zu)", ex, (unsigned long long)g_base, g_sz);
    std::string pdir = dir + "\\OpenMW_Plugins", sdir = pdir + "\\.shadow", flg = pdir + "\\reload.flag";
    CreateDirectoryA(pdir.c_str(), nullptr); CreateDirectoryA(sdir.c_str(), nullptr);
    WIN32_FIND_DATAA fd{};
    for (HANDLE h = FindFirstFileA((sdir + "\\*.dll").c_str(), &fd); h != INVALID_HANDLE_VALUE;) {
        do { DeleteFileA((sdir + "\\" + fd.cFileName).c_str()); } while (FindNextFileA(h, &fd)); FindClose(h); break;
    }
        OpenMWPluginAPI api{ OPENMW_NATIVE_API_VERSION, g_base, g_sz, &Log, &Scan, &NativeHook, &NativeUnhook, &NativeReadMemory, &NativeWriteMemory, &NativeSetSharedState, &NativeRegisterCmd, &NativeUnregisterCmd, &NativeEmitLuaEvent, &NativeGetPluginConfig, &NativeSetPluginConfig, &NativeGetPluginConfigInt, &NativeSetPluginConfigInt, &NativeIncrementPluginConfigInt, &NativeGetLoadedPluginCount, &NativeGetLoadedPluginName, &NativeResolveAddress, &NativeRegisterNativeFunction, &NativeRegisterAllowedRva, &NativeInvokeRva, &NativeSubmitAsyncTask, &NativeInvokeNativeFunction, &NativeHookVTable, &NativeWriteCoSaveRecord, &NativeReadCoSaveRecord, &NativeRegisterMessageListener, &NativeSendPluginMessage, &NativeRegisterGameEventListener, &NativeDispatchGameEvent, &NativeExposeSharedInterface, &NativeQuerySharedInterface, &NativeIsPluginLoaded, &NativeRegisterConsoleCommand, &NativeExecuteConsoleCommand, &NativeGetPlayerSnapshot, &NativeModActorVital, &NativeGiveItem, &NativeCastSpell, &NativeSetGameWeather, &NativeSetTimeScale, &NativeQueueMainThreadTask };
    if (!g_hPlugCmdMap) { g_hPlugCmdMap = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 4096, "Local\\OpenMW_PluginCmd"); if (g_hPlugCmdMap) g_pPlugCmdMap = (char*)MapViewOfFile(g_hPlugCmdMap, FILE_MAP_ALL_ACCESS, 0, 0, 4096); }
    NativeRegisterCmd("CALL_NATIVE", &OnCallNativeCmd);
    NativeRegisterCmd("SCAN_PATTERN", &OnScanPatternCmd);
    NativeRegisterCmd("INVOKE_RVA", &OnInvokeRvaCmd);
    NativeRegisterCmd("SUBMIT_ASYNC", &OnSubmitAsyncCmd);
    NativeRegisterCmd("GAME_EVENT", &OnGameEventCmd);
    NativeRegisterCmd("PLAYER_SNAP", &OnPlayerSnapCmd);
    NativeRegisterCmd("DRAIN_TASKS", &OnDrainTasksCmd);
    NativeRegisterCmd("reload_all", [](const char*, const char*) {
        char ex[MAX_PATH]; GetModuleFileNameA(nullptr, ex, MAX_PATH);
        std::string p(ex); p = p.substr(0, p.find_last_of("\\/")) + "\\OpenMW_Plugins\\reload.flag";
        if (FILE* fp = fopen(p.c_str(), "wb")) { fwrite("1", 1, 1, fp); fclose(fp); }
    });
    NativeRegisterCmd("csse_console", [](const char*, const char* pay) {
        char out[1024]{};
        if (pay && NativeExecuteConsoleCommand(pay, out, sizeof(out))) NativeSetSharedState("csse.console_out", out);
        else NativeSetSharedState("csse.console_out", "(unknown csse console command)");
    });
    NativeRegisterConsoleCommand("csse_ver", "Print CSSE SDK version and plugin count", &BuiltinCmd_CsseVer);
    NativeRegisterConsoleCommand("csse_help", "List registered CSSE console commands", &BuiltinCmd_CsseHelp);
    g_hAsyncThread = CreateThread(nullptr, 0, &AsyncWorkerThreadProc, nullptr, 0, nullptr);
    for (HANDLE h = FindFirstFileA((pdir + "\\*.dll").c_str(), &fd); h != INVALID_HANDLE_VALUE;) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            Plug pl{}; Log("[LOAD] Probing %s...", fd.cFileName);
            if (LoadShd(fd.cFileName, pdir + "\\" + fd.cFileName, sdir, api, pl)) { Log("[OK] Shadow-loaded: %s", fd.cFileName); g_plugs.push_back(pl); } else { Log("[FAIL] Plugin failed to load: %s", fd.cFileName); }
        } while (FindNextFileA(h, &fd)); FindClose(h); break;
    }
    PublishLoadedPlugins(); NativeSendPluginMessage("CSSE", "*", CSSE_MSG_POST_LOAD, nullptr, 0); PublishCsseRegistry(); uint64_t tHot = GetTickCount64();
    while (g_alive.load()) {
        Sleep(25);
        PollPluginCommands(); static uint32_t s_regTick = 0; if ((++s_regTick % 40) == 0) PublishCsseRegistry();
        if (GetTickCount64() - tHot < 500) continue;
        tHot = GetTickCount64();
        bool f = (GetFileAttributesA(flg.c_str()) != INVALID_FILE_ATTRIBUTES);
        if (f) DeleteFileA(flg.c_str());
        for (auto& p : g_plugs) {
            uint64_t mt = Mtime(p.src);
            if (mt && (f || mt != p.mt)) {
                Sleep(100); Log("[HOT-RELOAD] %s", p.name.c_str());
                UnloadShd(p); Plug nw{};
                if (LoadShd(p.name, p.src, sdir, api, nw)) { p = nw; Log("[HOT-RELOAD] Ready: %s", p.name.c_str()); }
            }
        }
    }
    g_asyncCv.notify_all();
    if (g_hAsyncThread) { WaitForSingleObject(g_hAsyncThread, 500); CloseHandle(g_hAsyncThread); g_hAsyncThread = nullptr; }
    return 0;
}
BOOL WINAPI DllMain(HINSTANCE hi, DWORD r, LPVOID) {
    if (r == DLL_PROCESS_ATTACH) { DisableThreadLibraryCalls(hi); InitVer(); CreateThread(nullptr, 0, Loader, nullptr, 0, nullptr); }
    else if (r == DLL_PROCESS_DETACH) { g_detaching.store(true); g_alive.store(false); if (g_log) { fflush(g_log); fclose(g_log); g_log = nullptr; } }
    return TRUE;
}
