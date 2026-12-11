#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>
#include <mmsystem.h>
#include <MinHook.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <atomic>
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;
using GlDrawArraysFn = void (APIENTRY*)(GLenum mode, GLint first, GLsizei count);
static GlDrawArraysFn g_origGlDrawArrays = nullptr;
static void* g_tGlDrawArrays = nullptr;
static thread_local bool t_inHook = false;

static LARGE_INTEGER g_freq{}, g_lastTick{};
static std::atomic<uint64_t> g_frames{0};
static std::atomic<int> g_targetFps{0};
static std::atomic<bool> g_hudVisible{true};
static HANDLE g_hMap = nullptr, g_hBridge = nullptr;
static char* g_pMap = nullptr;
static const char* g_pBridge = nullptr;
static int g_lastOvTog = -1;

static void DrawInProcessHUD(double fps, double peakSpd, bool hasBanner) {
    GLint vp[4]{}, oldScissor[4]{}, drawBuf = 0;
    GLfloat oldClear[4]{};
    GLboolean oldMask[4]{};
    glGetIntegerv(GL_VIEWPORT, vp);
    glGetIntegerv(GL_SCISSOR_BOX, oldScissor);
    glGetIntegerv(GL_DRAW_BUFFER, &drawBuf);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, oldClear);
    glGetBooleanv(GL_COLOR_WRITEMASK, oldMask);

    static bool s_loggedBuf = false;
    if (!s_loggedBuf && g_api && g_api->Log) {
        s_loggedBuf = true;
        g_api->Log("[EngineHooks] HUD draw active! drawBuf=0x%X vp=%d,%d %dx%d", drawBuf, vp[0], vp[1], vp[2], vp[3]);
    }
    if (vp[2] < 640 || vp[3] < 480) return;

    GLboolean wasScissor = glIsEnabled(GL_SCISSOR_TEST);
    glEnable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    auto rect = [](GLint rx, GLint ry, GLint rw, GLint rh, GLfloat r, GLfloat g, GLfloat b) {
        if (rw <= 0 || rh <= 0) return;
        glScissor(rx, ry, rw, rh);
        glClearColor(r, g, b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    };

    const GLint x = vp[0] + 18;
    const GLint y = vp[1] + vp[3] - 92;
    const GLint w = 320, h = 74;

    rect(x - 1, y - 1, w + 2, h + 2, 0.25f, 0.70f, 1.0f);
    rect(x, y, w, h, 0.045f, 0.060f, 0.085f);

    float fpsNorm = (float)(fps > 120.0 ? 120.0 : (fps < 0.0 ? 0.0 : fps)) / 120.0f;
    rect(x + 12, y + 48, w - 24, 10, 0.12f, 0.16f, 0.22f);
    rect(x + 12, y + 48, (GLint)((w - 24) * fpsNorm), 10, fps >= 58.0 ? 0.25f : 0.95f, fps >= 58.0 ? 0.85f : 0.65f, fps >= 58.0 ? 0.50f : 0.20f);

    float spdNorm = (float)(peakSpd > 4000.0 ? 4000.0 : (peakSpd < 0.0 ? 0.0 : peakSpd)) / 4000.0f;
    rect(x + 12, y + 26, w - 24, 10, 0.12f, 0.16f, 0.22f);
    if (peakSpd > 900.0)
        rect(x + 12, y + 26, (GLint)((w - 24) * spdNorm), 10, 0.30f, 0.95f, 0.55f);
    else
        rect(x + 12, y + 26, (GLint)((w - 24) * spdNorm), 10, 0.25f, 0.70f, 1.0f);

    if (hasBanner)
        rect(x + 12, y + 10, w - 24, 6, 1.0f, 0.84f, 0.25f);

    glClearColor(oldClear[0], oldClear[1], oldClear[2], oldClear[3]);
    glColorMask(oldMask[0], oldMask[1], oldMask[2], oldMask[3]);
    glScissor(oldScissor[0], oldScissor[1], oldScissor[2], oldScissor[3]);
    if (!wasScissor) glDisable(GL_SCISSOR_TEST);
}

static void APIENTRY Detour_GlDrawArrays(GLenum mode, GLint first, GLsizei count) {
    if (g_origGlDrawArrays) g_origGlDrawArrays(mode, first, count);
    if (t_inHook) return;

    static bool s_firstCall = false;
    if (!s_firstCall && g_api && g_api->Log) {
        s_firstCall = true;
        g_api->Log("[EngineHooks] glDrawArrays hit! mode=0x%X count=%d ctx=0x%p", mode, count, wglGetCurrentContext());
    }

    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    if (g_lastTick.QuadPart > 0 && g_freq.QuadPart > 0) {
        double dtMs = (double)(now.QuadPart - g_lastTick.QuadPart) * 1000.0 / (double)g_freq.QuadPart;
        if (dtMs < 10.0) return;
    }

    t_inHook = true;
    static bool wasF7 = false;
    bool f7Down = (GetAsyncKeyState(VK_F7) & 0x8000) != 0;
    if (f7Down && !wasF7) {
        bool next = !g_hudVisible.load(std::memory_order_relaxed);
        g_hudVisible.store(next, std::memory_order_relaxed);
        if (g_api && g_api->Log) g_api->Log("[EngineHooks] F7 OpenGL HUD visible=%d", next ? 1 : 0);
    }
    wasF7 = f7Down;

    if (!g_pBridge) {
        if (!g_hBridge) g_hBridge = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\OpenMW_NativeBridge");
        if (g_hBridge) g_pBridge = (const char*)MapViewOfFile(g_hBridge, FILE_MAP_READ, 0, 0, 4096);
    }

    double peakSpd = 0.0;
    bool hasBanner = false;
    if (g_pBridge) {
        if (const char* s = strstr(g_pBridge, "targetFps=")) {
            int tf = atoi(s + 10);
            if (tf >= 0 && tf <= 500) g_targetFps.store(tf, std::memory_order_relaxed);
        }
        if (const char* s = strstr(g_pBridge, "mousePeakSpd=")) peakSpd = atof(s + 13);
        if (const char* s = strstr(g_pBridge, "ovToggle=")) {
            int t = atoi(s + 9);
            if (g_lastOvTog != -1 && t != g_lastOvTog) g_hudVisible.store(!g_hudVisible.load(std::memory_order_relaxed), std::memory_order_relaxed);
            g_lastOvTog = t;
        }
        if (const char* s = strstr(g_pBridge, "ovBanner=")) {
            if (s[9] != '\0' && s[9] != '\r' && s[9] != '\n') hasBanner = true;
        }
    }

    int cap = g_targetFps.load(std::memory_order_relaxed);
    if (cap > 0 && g_lastTick.QuadPart > 0 && g_freq.QuadPart > 0) {
        double targetTicks = (double)g_freq.QuadPart / (double)cap;
        QueryPerformanceCounter(&now);
        while ((double)(now.QuadPart - g_lastTick.QuadPart) < targetTicks) {
            double remMs = (targetTicks - (double)(now.QuadPart - g_lastTick.QuadPart)) * 1000.0 / (double)g_freq.QuadPart;
            if (remMs > 2.0) Sleep(1);
            QueryPerformanceCounter(&now);
        }
    }

    QueryPerformanceCounter(&now);
    uint64_t f = g_frames.fetch_add(1, std::memory_order_relaxed) + 1;
    static double s_fps = 60.0;
    if (g_lastTick.QuadPart > 0 && g_freq.QuadPart > 0) {
        double dtMs = (double)(now.QuadPart - g_lastTick.QuadPart) * 1000.0 / (double)g_freq.QuadPart;
        if (dtMs > 0.01) s_fps = 1000.0 / dtMs;
        if (g_pMap && (f % 4 == 0)) {
            snprintf(g_pMap, 512, "frames=%llu\nframeMs=%.2f\nrealFps=%.1f\ntargetFps=%d\n",
                (unsigned long long)f, dtMs, s_fps, cap);
        }
    }
    g_lastTick = now;

    if (g_hudVisible.load(std::memory_order_relaxed) && wglGetCurrentContext()) {
        DrawInProcessHUD(s_fps, peakSpd, hasBanner);
    }
    t_inHook = false;
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api;
    timeBeginPeriod(1);
    QueryPerformanceFrequency(&g_freq);
    g_hMap = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 512, "Local\\OpenMW_EngineFrame");
    if (g_hMap) g_pMap = (char*)MapViewOfFile(g_hMap, FILE_MAP_ALL_ACCESS, 0, 0, 512);

    HMODULE hGl = GetModuleHandleA("opengl32.dll");
    if (!hGl) hGl = LoadLibraryA("opengl32.dll");
    g_tGlDrawArrays = hGl ? (void*)GetProcAddress(hGl, "glDrawArrays") : nullptr;
    if (!g_tGlDrawArrays) return false;

    MH_STATUS st = MH_Initialize();
    if (st != MH_OK && st != MH_ERROR_ALREADY_INITIALIZED) return false;
    if (MH_CreateHook(g_tGlDrawArrays, (void*)&Detour_GlDrawArrays, (void**)&g_origGlDrawArrays) != MH_OK) return false;
    if (MH_EnableHook(g_tGlDrawArrays) != MH_OK) return false;

    if (g_api && g_api->Log) g_api->Log("[EngineHooks] Hooked opengl32!glDrawArrays at 0x%p", g_tGlDrawArrays);
    return true;
}

extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    if (g_tGlDrawArrays) { MH_DisableHook(g_tGlDrawArrays); MH_RemoveHook(g_tGlDrawArrays); g_tGlDrawArrays = nullptr; }
    MH_Uninitialize();
    if (g_pBridge) { UnmapViewOfFile(g_pBridge); g_pBridge = nullptr; }
    if (g_hBridge) { CloseHandle(g_hBridge); g_hBridge = nullptr; }
    if (g_pMap) { UnmapViewOfFile(g_pMap); g_pMap = nullptr; }
    if (g_hMap) { CloseHandle(g_hMap); g_hMap = nullptr; }
    timeEndPeriod(1);
}
