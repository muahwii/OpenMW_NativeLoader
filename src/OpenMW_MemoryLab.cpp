#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;

static void InspectHostPE() {
    if (!g_api || !g_api->exeBase || !g_api->SetSharedState) return;
    auto* dos = (const IMAGE_DOS_HEADER*)g_api->exeBase;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    auto* nt = (const IMAGE_NT_HEADERS64*)(g_api->exeBase + (uintptr_t)dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    char epStr[32]{}, tsStr[32]{}, secStr[256]{};
    snprintf(epStr, sizeof(epStr), "0x%lX", (unsigned long)nt->OptionalHeader.AddressOfEntryPoint);
    snprintf(tsStr, sizeof(tsStr), "%lu", (unsigned long)nt->OptionalHeader.SizeOfCode);
    const auto* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections && i < 12; ++i) {
        char item[48]{};
        snprintf(item, sizeof(item), "%s%.8s:0x%lX(%luK)", i ? "," : "", (const char*)sec[i].Name,
            (unsigned long)sec[i].VirtualAddress, (unsigned long)(sec[i].Misc.VirtualSize / 1024));
        strncat(secStr, item, sizeof(secStr) - strlen(secStr) - 1);
    }
    g_api->SetSharedState("peEntryRva", epStr);
    g_api->SetSharedState("peCodeBytes", tsStr);
    g_api->SetSharedState("peSections", secStr);
    if (g_api->Log) g_api->Log("[MemoryLab] Host PE EntryRVA=%s Code=%s B Sections=[%s]", epStr, tsStr, secStr);
}

static void OnMemPeek(const char*, const char* pay) {
    if (!g_api || !g_api->ReadMemory || !g_api->SetSharedState || !pay) return;
    uintptr_t rva = 0; int len = 16;
    if (sscanf(pay, "%llx|%d", (unsigned long long*)&rva, &len) < 1) return;
    if (len < 1) len = 1;
    if (len > 64) len = 64;
    unsigned char buf[64]{};
    char out[256]{};
    if (g_api->ReadMemory(g_api->exeBase + rva, buf, (size_t)len)) {
        int pos = snprintf(out, sizeof(out), "RVA+0x%llX:", (unsigned long long)rva);
        for (int i = 0; i < len && pos + 4 < (int)sizeof(out); ++i) {
            pos += snprintf(out + pos, sizeof(out) - (size_t)pos, " %02X", buf[i]);
        }
    } else {
        snprintf(out, sizeof(out), "RVA+0x%llX: <unmapped>", (unsigned long long)rva);
    }
    g_api->SetSharedState("probeHex", out);
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api;
    if (!g_api || g_api->apiVersion < 13) return false;
    InspectHostPE();
    if (g_api->RegisterCommandListener) g_api->RegisterCommandListener("MEM_PEEK", &OnMemPeek);
    OnMemPeek("MEM_PEEK", "1000|16");
    return true;
}

extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    if (g_api && g_api->UnregisterCommandListener) g_api->UnregisterCommandListener("MEM_PEEK");
    if (g_api && g_api->SetSharedState) {
        for (const char* k : {"peEntryRva","peCodeBytes","peSections","probeHex"}) g_api->SetSharedState(k, "");
    }
}
