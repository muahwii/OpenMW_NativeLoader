#pragma once
#include <windows.h>
#include <cstdint>
#include <cstddef>

#define OPENMW_NATIVE_API_VERSION 1

struct OpenMWPluginAPI {
    uint32_t apiVersion;
    uintptr_t exeBase;
    size_t exeSize;
    void (*Log)(const char* fmt, ...);
    uintptr_t (*FindPattern)(const char* pattern);
};

typedef bool (*OpenMWPluginInitFn)(const OpenMWPluginAPI* api);
typedef void (*OpenMWPluginShutdownFn)();
