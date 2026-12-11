#pragma once
#include <windows.h>
#include <cstdint>
#include <cstddef>

#define OPENMW_NATIVE_API_VERSION 17

typedef void (*OpenMWPluginCmdFn)(const char* channel, const char* payload);

struct OpenMWPluginAPI {
    uint32_t apiVersion;
    uintptr_t exeBase;
    size_t exeSize;
    void (*Log)(const char* fmt, ...);
    uintptr_t (*FindPattern)(const char* pattern);
    bool (*HookFunction)(uintptr_t targetAddr, void* detourFn, void** outTrampoline, size_t stealBytes);
    bool (*UnhookFunction)(uintptr_t targetAddr, void* trampoline, size_t stealBytes);
    bool (*ReadMemory)(uintptr_t addr, void* outBuf, size_t len);
    bool (*WriteMemory)(uintptr_t addr, const void* data, size_t len);
    void (*SetSharedState)(const char* key, const char* value);
    void (*RegisterCommandListener)(const char* channel, OpenMWPluginCmdFn callback);
    void (*UnregisterCommandListener)(const char* channel);
    void (*EmitLuaEvent)(const char* channel, const char* payload);
    bool (*GetPluginConfig)(const char* pluginName, const char* key, const char* defaultVal, char* outBuf, size_t bufSize);
    bool (*SetPluginConfig)(const char* pluginName, const char* key, const char* value);
    int (*GetPluginConfigInt)(const char* pluginName, const char* key, int defaultVal);
    bool (*SetPluginConfigInt)(const char* pluginName, const char* key, int value);
    int (*IncrementPluginConfigInt)(const char* pluginName, const char* key, int delta, int defaultVal);
    size_t (*GetLoadedPluginCount)();
    bool (*GetLoadedPluginName)(size_t index, char* outBuf, size_t bufSize);
    uintptr_t (*ResolveAddress)(const char* symbolName, const char* idaPattern);
    bool (*RegisterNativeFunction)(const char* funcName, void (*fn)(const char* arg, char* outBuf, size_t bufSize));
    bool (*RegisterAllowedRva)(uintptr_t rva);
    bool (*InvokeRva)(uintptr_t rva, const char* sig, const uint64_t* args, uint64_t* outRet);
    bool (*SubmitAsyncTask)(const char* taskId, const char* funcName, const char* arg);
    bool (*InvokeNativeFunction)(const char* funcName, const char* arg, char* outBuf, size_t bufSize);
    bool (*HookVTable)(void** vtable, size_t slotIndex, void* detourFn, void** outOrigFn);
    bool (*WriteCoSaveRecord)(const char* saveSlot, const char* fourcc, const void* data, size_t len);
    size_t (*ReadCoSaveRecord)(const char* saveSlot, const char* fourcc, void* outBuf, size_t bufSize);
};

typedef bool (*OpenMWPluginInitFn)(const OpenMWPluginAPI* api);
typedef void (*OpenMWPluginShutdownFn)();