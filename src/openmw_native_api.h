#pragma once
#include <windows.h>
#include <cstdint>
#include <cstddef>

#define OPENMW_NATIVE_API_VERSION 2

struct OpenMWPluginAPI {
    uint32_t apiVersion;
    uintptr_t exeBase;
    size_t exeSize;
    void (*Log)(const char* fmt, ...);
    uintptr_t (*FindPattern)(const char* pattern);
    bool (*HookFunction)(uintptr_t targetAddr, void* detourFn, void** outTrampoline, size_t stealBytes);
    bool (*UnhookFunction)(uintptr_t targetAddr, void* trampoline, size_t stealBytes);
};

typedef bool (*OpenMWPluginInitFn)(const OpenMWPluginAPI* api);
typedef void (*OpenMWPluginShutdownFn)();