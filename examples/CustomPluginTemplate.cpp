#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api;
    if (!g_api) return false;
    if (g_api->Log) {
        g_api->Log("[CustomPlugin] Loaded SDK v%u! exeBase=0x%llX exeSize=%zu",
            g_api->apiVersion, (unsigned long long)g_api->exeBase, g_api->exeSize);
    }
    if (g_api->apiVersion >= 3 && g_api->SetSharedState) {
        g_api->SetSharedState("customPluginActive", "1");
    }
    return true;
}

extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    if (g_api && g_api->apiVersion >= 3 && g_api->SetSharedState) {
        g_api->SetSharedState("customPluginActive", "");
    }
    if (g_api && g_api->Log) {
        g_api->Log("[CustomPlugin] Unloaded cleanly.");
    }
}