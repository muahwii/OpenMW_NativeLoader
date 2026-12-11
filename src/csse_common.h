#pragma once
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <type_traits>
#include "openmw_native_api.h"

namespace csse {

class Runtime {
public:
    static bool Bind(const OpenMWPluginAPI* api, uint32_t minSdkVersion = OPENMW_NATIVE_API_VERSION) {
        if (!api || api->apiVersion < minSdkVersion) return false;
        s_api = api;
        return true;
    }

    static const OpenMWPluginAPI* Api() { return s_api; }

    static bool OnMessage(const char* pluginName, CSSEMessageCallback cb) {
        return (s_api && s_api->RegisterMessageListener) ? s_api->RegisterMessageListener(pluginName, cb) : false;
    }

    static bool SendTo(const char* sender, const char* targetPlugin, uint32_t type, const void* data = nullptr, size_t len = 0) {
        return (s_api && s_api->SendPluginMessage) ? s_api->SendPluginMessage(sender, targetPlugin, type, data, len) : false;
    }

    static bool Broadcast(const char* sender, uint32_t type, const void* data = nullptr, size_t len = 0) {
        return SendTo(sender, "*", type, data, len);
    }

    static bool OnGameEvent(const char* eventName, CSSEGameEventCallback cb) {
        return (s_api && s_api->RegisterGameEventListener) ? s_api->RegisterGameEventListener(eventName, cb) : false;
    }

    static bool ExposeInterface(const char* name, void* ifacePtr) {
        return (s_api && s_api->ExposeSharedInterface) ? s_api->ExposeSharedInterface(name, ifacePtr) : false;
    }

    template <typename T>
    static T* QueryInterface(const char* name) {
        if (!s_api || !s_api->QuerySharedInterface) return nullptr;
        return static_cast<T*>(s_api->QuerySharedInterface(name));
    }

    static bool OnConsoleCommand(const char* cmdName, const char* helpText, CSSEConsoleCmdCallback cb) {
        return (s_api && s_api->RegisterConsoleCommand) ? s_api->RegisterConsoleCommand(cmdName, helpText, cb) : false;
    }

    static bool ExecConsole(const char* cmdLine, char* outReply, size_t replySize) {
        return (s_api && s_api->ExecuteConsoleCommand) ? s_api->ExecuteConsoleCommand(cmdLine, outReply, replySize) : false;
    }

    static bool IsPluginLoaded(const char* dllName) {
        return (s_api && s_api->IsPluginLoaded) ? s_api->IsPluginLoaded(dllName) : false;
    }

private:
    static inline const OpenMWPluginAPI* s_api = nullptr;
};

class ScopedVTableHook {
public:
    ScopedVTableHook() = default;
    ~ScopedVTableHook() { Restore(); }
    ScopedVTableHook(const ScopedVTableHook&) = delete;
    ScopedVTableHook& operator=(const ScopedVTableHook&) = delete;

    bool Install(void** vtable, size_t slotIndex, void* detourFn) {
        Restore();
        const auto* api = Runtime::Api();
        if (!api || !api->HookVTable) return false;
        void* orig = nullptr;
        if (!api->HookVTable(vtable, slotIndex, detourFn, &orig)) return false;
        m_vtable = vtable;
        m_slot = slotIndex;
        m_orig = orig;
        return true;
    }

    void Restore() {
        const auto* api = Runtime::Api();
        if (m_vtable && m_orig && api && api->HookVTable) {
            void* unused = nullptr;
            api->HookVTable(m_vtable, m_slot, m_orig, &unused);
        }
        m_vtable = nullptr;
        m_orig = nullptr;
        m_slot = 0;
    }

    template <typename Fn>
    Fn Original() const { return reinterpret_cast<Fn>(m_orig); }

private:
    void** m_vtable = nullptr;
    size_t m_slot = 0;
    void* m_orig = nullptr;
};

struct CoSave {
    template <typename T>
    static bool WriteStruct(const char* saveSlot, const char* fourcc, const T& value) {
        static_assert(std::is_trivially_copyable_v<T>, "CoSave structs must be trivially copyable");
        const auto* api = Runtime::Api();
        if (!api || !api->WriteCoSaveRecord) return false;
        return api->WriteCoSaveRecord(saveSlot, fourcc, &value, sizeof(T));
    }

    template <typename T>
    static bool ReadStruct(const char* saveSlot, const char* fourcc, T& outValue) {
        static_assert(std::is_trivially_copyable_v<T>, "CoSave structs must be trivially copyable");
        const auto* api = Runtime::Api();
        if (!api || !api->ReadCoSaveRecord) return false;
        return api->ReadCoSaveRecord(saveSlot, fourcc, &outValue, sizeof(T)) == sizeof(T);
    }
};

class Config {
public:
    explicit Config(const char* pluginName) : m_name(pluginName) {}

    int GetInt(const char* key, int defVal = 0) const {
        const auto* api = Runtime::Api();
        return (api && api->GetPluginConfigInt) ? api->GetPluginConfigInt(m_name, key, defVal) : defVal;
    }

    bool SetInt(const char* key, int val) const {
        const auto* api = Runtime::Api();
        return (api && api->SetPluginConfigInt) ? api->SetPluginConfigInt(m_name, key, val) : false;
    }

    int Increment(const char* key, int delta = 1, int defVal = 0) const {
        const auto* api = Runtime::Api();
        return (api && api->IncrementPluginConfigInt) ? api->IncrementPluginConfigInt(m_name, key, delta, defVal) : defVal;
    }

private:
    const char* m_name;
};

struct Actor {
static bool GetPlayer(CSSEPlayerSnapshot& outSnap) {
const auto* api = Runtime::Api();
return (api && api->GetPlayerSnapshot) ? api->GetPlayerSnapshot(&outSnap) : false;
}
static bool ModVital(const char* actorId, const char* vital, double delta) {
const auto* api = Runtime::Api();
return (api && api->ModActorVital) ? api->ModActorVital(actorId, vital, delta) : false;
}
static bool GiveItem(const char* actorId, const char* recordId, int count = 1) {
const auto* api = Runtime::Api();
return (api && api->GiveItem) ? api->GiveItem(actorId, recordId, count) : false;
}
static bool CastSpell(const char* casterId, const char* spellId, const char* targetId = "target") {
const auto* api = Runtime::Api();
return (api && api->CastSpell) ? api->CastSpell(casterId, spellId, targetId) : false;
}
};struct World {
static bool SetWeather(const char* weatherId) {
const auto* api = Runtime::Api();
return (api && api->SetGameWeather) ? api->SetGameWeather(weatherId) : false;
}
static bool SetTimeScale(double scale) {
const auto* api = Runtime::Api();
return (api && api->SetTimeScale) ? api->SetTimeScale(scale) : false;
}
static bool QueueTask(CSSEMainThreadTaskFn fn, void* userData = nullptr) {
const auto* api = Runtime::Api();
return (api && api->QueueMainThreadTask) ? api->QueueMainThreadTask(fn, userData) : false;
}
};
} // namespace csse