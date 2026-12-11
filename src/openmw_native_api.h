#pragma once
#include <windows.h>
#include <cstdint>
#include <cstddef>

#define OPENMW_NATIVE_API_VERSION 20

enum CSSEMessageType : uint32_t {
    CSSE_MSG_POST_LOAD   = 1,
    CSSE_MSG_SAVE_GAME   = 2,
    CSSE_MSG_LOAD_GAME   = 3,
    CSSE_MSG_DATA_LOADED = 4,
    CSSE_MSG_USER        = 1000
};

struct CSSEMessage {
    const char* sender;
    uint32_t type;
    const void* data;
    size_t dataLen;
};

struct CSSEGameEvent {
    const char* eventName;
    const char* sourceId;
    const char* targetId;
    const char* extra;
    double value;
};

struct CSSEPluginInfo {
    uint32_t infoVersion;
    const char* name;
    const char* author;
    const char* version;
    uint32_t minSdkVersion;
    const char* requiredPlugins;
};

struct CSSEPlayerSnapshot {
    double health;
    double maxHealth;
    double magicka;
    double maxMagicka;
    double fatigue;
    double maxFatigue;
    double gameHour;
    bool isExterior;
    char cellName[128];
    char equippedWeapon[128];
};

typedef void (*OpenMWPluginCmdFn)(const char* channel, const char* payload);
typedef void (*CSSEMessageCallback)(const CSSEMessage* msg);
typedef void (*CSSEGameEventCallback)(const CSSEGameEvent* ev);
typedef void (*CSSEConsoleCmdCallback)(const char* args, char* outReply, size_t replySize);
typedef void (*CSSEMainThreadTaskFn)(void* userData);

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
    bool (*RegisterMessageListener)(const char* pluginName, CSSEMessageCallback callback);
    bool (*SendPluginMessage)(const char* sender, const char* targetPlugin, uint32_t type, const void* data, size_t dataLen);
    bool (*RegisterGameEventListener)(const char* eventName, CSSEGameEventCallback callback);
    void (*DispatchGameEvent)(const char* eventName, const char* sourceId, const char* targetId, const char* extra, double value);
    bool (*ExposeSharedInterface)(const char* interfaceName, void* ifacePtr);
    void* (*QuerySharedInterface)(const char* interfaceName);
    bool (*IsPluginLoaded)(const char* pluginName);
    bool (*RegisterConsoleCommand)(const char* cmdName, const char* helpText, CSSEConsoleCmdCallback callback);
    bool (*ExecuteConsoleCommand)(const char* cmdLine, char* outReply, size_t replySize);
    bool (*GetPlayerSnapshot)(CSSEPlayerSnapshot* outSnap);
    bool (*ModActorVital)(const char* actorId, const char* vitalName, double delta);
    bool (*GiveItem)(const char* actorId, const char* recordId, int count);
    bool (*CastSpell)(const char* casterId, const char* spellId, const char* targetId);
    bool (*SetGameWeather)(const char* weatherId);
    bool (*SetTimeScale)(double scale);
    bool (*QueueMainThreadTask)(CSSEMainThreadTaskFn taskFn, void* userData);
};

typedef bool (*OpenMWPluginQueryFn)(const OpenMWPluginAPI* api, CSSEPluginInfo* outInfo);
typedef bool (*OpenMWPluginInitFn)(const OpenMWPluginAPI* api);
typedef void (*OpenMWPluginShutdownFn)();