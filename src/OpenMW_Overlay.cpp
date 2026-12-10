#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dwmapi.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <atomic>
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;
static std::atomic<bool> g_run{false};
static std::atomic<bool> g_visible{true}, g_togLogged{true};
static HANDLE g_th = nullptr;
static HWND g_ovWnd = nullptr;
static HHOOK g_kbHook = nullptr;
static int g_lastOvTog = -1, g_ovPosX = 18, g_ovPosY = 18;
static COLORREF g_accent = RGB(64, 180, 255);

static LRESULT CALLBACK LowLevelKb(int code, WPARAM wp, LPARAM lp) {
    static bool f7Held = false;
    if (code == HC_ACTION) {
        KBDLLHOOKSTRUCT* kb = (KBDLLHOOKSTRUCT*)lp;
        if (kb && kb->vkCode == VK_F7) {
            bool isUp = (wp == WM_KEYUP || wp == WM_SYSKEYUP || (kb->flags & LLKHF_UP) != 0);
            if (!isUp && !f7Held) { f7Held = true; g_visible.store(!g_visible.load()); g_togLogged.store(false); }
            else if (isUp) { f7Held = false; }
        }
    }
    return CallNextHookEx(g_kbHook, code, wp, lp);
}

static HWND FindOpenMWWindow() {
    for (HWND h = GetTopWindow(nullptr); h; h = GetNextWindow(h, GW_HWNDNEXT)) {
        if (h == g_ovWnd || !IsWindowVisible(h) || IsIconic(h)) continue;
        DWORD wp = 0; GetWindowThreadProcessId(h, &wp);
        if (wp == GetCurrentProcessId()) {
            RECT rc{}; GetClientRect(h, &rc);
            if (rc.right - rc.left >= 1280 && rc.bottom - rc.top >= 720) return h;
        }
    }
    return nullptr;
}

static void ParseFrame(double& fpsOut, double& msOut) {
    static ULONGLONG prevFrames = 0, prevTick = 0;
    static double lastFps = 0.0, lastMs = 0.0;
    DWM_TIMING_INFO ti{};
    ti.cbSize = sizeof(ti);
    if (SUCCEEDED(DwmGetCompositionTimingInfo(nullptr, &ti))) {
        ULONGLONG curTick = GetTickCount64();
        if (prevTick > 0 && curTick > prevTick && ti.cFrameConfirmed >= prevFrames) {
            double dt = (double)(curTick - prevTick) / 1000.0;
            double df = (double)(ti.cFrameConfirmed - prevFrames);
            if (df > 0.0 && dt > 0.05) {
                lastFps = df / dt;
                lastMs = 1000.0 / lastFps;
            }
        }
        if (curTick - prevTick >= 250) {
            prevFrames = ti.cFrameConfirmed;
            prevTick = curTick;
        }
    }
    fpsOut = lastFps;
    msOut = lastMs;
}

static void ParseShared(char* baseOut, double& peakSpd, int& reloads, char* bannerOut) {
    HANDLE hm = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\OpenMW_NativeBridge");
    if (!hm) return;
    if (const char* p = (const char*)MapViewOfFile(hm, FILE_MAP_READ, 0, 0, 4096)) {
        if (const char* s = strstr(p, "exeBase=")) sscanf(s + 8, "%31s", baseOut);
        if (const char* s = strstr(p, "mousePeakSpd=")) peakSpd = atof(s + 13);
        if (const char* s = strstr(p, "reloadCount=")) reloads = atoi(s + 12);
        if (const char* s = strstr(p, "ovX=")) g_ovPosX = atoi(s + 4);
        if (const char* s = strstr(p, "ovY=")) g_ovPosY = atoi(s + 4);
        if (const char* s = strstr(p, "ovColor=")) {
            unsigned int rgb = 0;
            if (sscanf(s + 8, "%x", &rgb) == 1) g_accent = RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
        }
        if (const char* s = strstr(p, "ovToggle=")) {
            int t = atoi(s + 9);
            if (g_lastOvTog != -1 && t != g_lastOvTog) g_visible.store(!g_visible.load());
            g_lastOvTog = t;
        }
        if (const char* s = strstr(p, "ovBanner=")) {
            const char* e = strpbrk(s + 9, "\r\n");
            size_t n = e ? (size_t)(e - (s + 9)) : strlen(s + 9);
            if (n > 95) n = 95;
            memcpy(bannerOut, s + 9, n);
            bannerOut[n] = 0;
        }
        UnmapViewOfFile(p);
    }
    CloseHandle(hm);
}

static void RenderLayered(HWND hwnd, int x, int y) {
    const int W = 380, H = 94;
    HDC scr = GetDC(nullptr), mem = CreateCompatibleDC(scr);
    BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    uint32_t* px = nullptr;
    HBITMAP bmp = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, (void**)&px, nullptr, 0);
    HBITMAP oldBmp = (HBITMAP)SelectObject(mem, bmp);

    RECT rc{0, 0, W, H};
    HBRUSH bg = CreateSolidBrush(RGB(14, 18, 24));
    FillRect(mem, &rc, bg); DeleteObject(bg);
    HPEN pen = CreatePen(PS_SOLID, 2, g_accent);
    SelectObject(mem, pen); SelectObject(mem, GetStockObject(NULL_BRUSH));
    Rectangle(mem, 0, 0, W, H); DeleteObject(pen);

    char baseStr[32] = "0x0", banner[96] = {0};
    double spd = 0.0, fps = 0.0, fms = 0.0; int rel = 0;
    ParseShared(baseStr, spd, rel, banner);
    ParseFrame(fps, fms);

    SetBkMode(mem, TRANSPARENT);
    HFONT fnt = CreateFontA(15, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET, 0, 0, NONANTIALIASED_QUALITY, FIXED_PITCH, "Consolas");
    HFONT oldF = (HFONT)SelectObject(mem, fnt);
    SetTextColor(mem, g_accent);
    const char* hdr = "OpenMW_NativeLoader v1.8.0 [F7 Toggle]";
    TextOutA(mem, 10, 8, hdr, (int)strlen(hdr));

    char line1[128], line2[128];
    snprintf(line1, sizeof(line1), "FPS: %.1f (%.2fms) | Base: %s | Rel: %d", fps, fms, baseStr, rel);
    snprintf(line2, sizeof(line2), "Flick Vel: %6.0f px/s", spd);
    SetTextColor(mem, RGB(230, 240, 250));
    TextOutA(mem, 10, 28, line1, (int)strlen(line1));
    TextOutA(mem, 10, 48, line2, (int)strlen(line2));

    int barW = (int)((spd > 4000.0 ? 4000.0 : spd) / 4000.0 * 160.0);
    RECT barBg{ 195, 50, 360, 62 }, barFg{ 195, 50, 195 + barW, 62 };
    HBRUSH b1 = CreateSolidBrush(RGB(35, 45, 60)), b2 = CreateSolidBrush(spd > 900.0 ? RGB(80, 240, 140) : g_accent);
    FillRect(mem, &barBg, b1); FillRect(mem, &barFg, b2);
    DeleteObject(b1); DeleteObject(b2);

    if (banner[0]) { SetTextColor(mem, RGB(255, 220, 95)); TextOutA(mem, 10, 68, banner, (int)strlen(banner)); }
    SelectObject(mem, oldF); DeleteObject(fnt);

    if (px) {
        for (int i = 0; i < W * H; ++i) {
            uint32_t c = px[i] & 0x00FFFFFF;
            uint32_t a = (c == 0x000E1218) ? 225u : 255u;
            uint32_t r = ((c >> 16) & 0xFF) * a / 255u;
            uint32_t g = ((c >> 8) & 0xFF) * a / 255u;
            uint32_t b = (c & 0xFF) * a / 255u;
            px[i] = (a << 24) | (r << 16) | (g << 8) | b;
        }
    }

    POINT dst{x, y}, src{0, 0}; SIZE sz{W, H};
    BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(hwnd, scr, &dst, &sz, mem, &src, 0, &bf, ULW_ALPHA);

    SelectObject(mem, oldBmp); DeleteObject(bmp); DeleteDC(mem); ReleaseDC(nullptr, scr);
}

static LRESULT CALLBACK OvProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static DWORD WINAPI OverlayThread(LPVOID) {
    WNDCLASSA wc{}; wc.lpfnWndProc = OvProc; wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "OpenMW_NativeOverlayULW";
    RegisterClassA(&wc);

    g_ovWnd = CreateWindowExA(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        wc.lpszClassName, "OpenMW Native Overlay", WS_POPUP,
        24, 24, 380, 94, nullptr, nullptr, wc.hInstance, nullptr);
    g_kbHook = SetWindowsHookExA(WH_KEYBOARD_LL, LowLevelKb, GetModuleHandleA(nullptr), 0);
    if (g_api && g_api->Log) g_api->Log("[OpenMW_Overlay] ULW HUD HWND=0x%p kbHook=0x%p", g_ovWnd, g_kbHook);

    uint64_t lastPaint = 0;
    bool wasShown = false;
    while (g_run.load()) {
        if (!g_togLogged.exchange(true) && g_api && g_api->Log) g_api->Log("[OpenMW_Overlay] F7 toggled visible=%d", g_visible.load() ? 1 : 0);
        HWND game = FindOpenMWWindow();
        bool show = g_visible.load() && (game != nullptr);
        if (show) {
            POINT pt{ g_ovPosX, g_ovPosY };
            ClientToScreen(game, &pt);
            if (!wasShown) { ShowWindow(g_ovWnd, SW_SHOWNOACTIVATE); wasShown = true; }
            SetWindowPos(g_ovWnd, HWND_TOPMOST, pt.x, pt.y, 380, 94, SWP_NOACTIVATE | SWP_NOSIZE);
            if (GetTickCount64() - lastPaint >= 33) {
                RenderLayered(g_ovWnd, pt.x, pt.y);
                lastPaint = GetTickCount64();
            }
        } else if (wasShown) {
            ShowWindow(g_ovWnd, SW_HIDE);
            wasShown = false;
        }
        MSG msg{};
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
        Sleep(10);
    }
    if (g_kbHook) { UnhookWindowsHookEx(g_kbHook); g_kbHook = nullptr; }
    if (g_ovWnd) { DestroyWindow(g_ovWnd); g_ovWnd = nullptr; }
    UnregisterClassA("OpenMW_NativeOverlayULW", wc.hInstance);
    return 0;
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api; g_run.store(true);
    g_th = CreateThread(nullptr, 0, OverlayThread, nullptr, 0, nullptr);
    return true;
}
extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    g_run.store(false);
    if (g_th) { WaitForSingleObject(g_th, 1000); CloseHandle(g_th); g_th = nullptr; }
}
static void ParseFrame(double& fpsOut, double& msOut) {
    static ULONGLONG prevFrames = 0, prevTick = 0; static double lastFps = 0.0, lastMs = 0.0;
    DWM_TIMING_INFO ti{}; ti.cbSize = sizeof(ti);
    if (SUCCEEDED(DwmGetCompositionTimingInfo(nullptr, &ti))) {
        ULONGLONG curTick = GetTickCount64();
        if (prevTick > 0 && curTick > prevTick && ti.cFrameConfirmed >= prevFrames) {
            double dt = (double)(curTick - prevTick) / 1000.0, df = (double)(ti.cFrameConfirmed - prevFrames);
            if (df > 0.0 && dt > 0.05) { lastFps = df / dt; lastMs = 1000.0 / lastFps; }
        }
        if (curTick - prevTick >= 250) { prevFrames = ti.cFrameConfirmed; prevTick = curTick; g_fpsHist[g_fpsIdx % 60] = lastFps; g_fpsIdx++; }
    }
    fpsOut = lastFps; msOut = lastMs;
}
static void ParseShared(char* baseOut, double& peakSpd, int& reloads, char* bannerOut) {
    HANDLE hm = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\OpenMW_NativeBridge"); if (!hm) return;
    if (const char* p = (const char*)MapViewOfFile(hm, FILE_MAP_READ, 0, 0, 4096)) {
        if (const char* s = strstr(p, "exeBase=")) sscanf(s + 8, "%31s", baseOut);
        if (const char* s = strstr(p, "mousePeakSpd=")) peakSpd = atof(s + 13);
        if (const char* s = strstr(p, "reloadCount=")) reloads = atoi(s + 12);
        if (const char* s = strstr(p, "ovX=")) g_ovPosX = atoi(s + 4);
        if (const char* s = strstr(p, "ovY=")) g_ovPosY = atoi(s + 4);
        if (const char* s = strstr(p, "ovColor=")) { unsigned int rgb = 0; if (sscanf(s + 8, "%x", &rgb) == 1) g_accent = RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF); }
        if (const char* s = strstr(p, "ovToggle=")) { int t = atoi(s + 9); if (g_lastOvTog != -1 && t != g_lastOvTog) g_visible.store(!g_visible.load()); g_lastOvTog = t; }
        if (const char* s = strstr(p, "ovBanner=")) { const char* e = strpbrk(s + 9, "\r\n"); size_t n = e ? (size_t)(e - (s + 9)) : strlen(s + 9); if (n > 95) n = 95; memcpy(bannerOut, s + 9, n); bannerOut[n] = 0; }
        UnmapViewOfFile(p);
    }
    CloseHandle(hm);
}
static void RenderLayered(HWND hwnd, int x, int y) {
    const int W = 396, H = 126; HDC scr = GetDC(nullptr), mem = CreateCompatibleDC(scr);
    BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    uint32_t* px = nullptr; HBITMAP bmp = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, (void**)&px, nullptr, 0); HBITMAP oldBmp = (HBITMAP)SelectObject(mem, bmp);
    RECT rc{0, 0, W, H}; HBRUSH bg = CreateSolidBrush(RGB(14, 18, 24)); FillRect(mem, &rc, bg); DeleteObject(bg);
    HPEN pen = CreatePen(PS_SOLID, 2, g_accent); SelectObject(mem, pen); SelectObject(mem, GetStockObject(NULL_BRUSH)); Rectangle(mem, 0, 0, W, H); DeleteObject(pen);
    char baseStr[32] = "0x0", banner[96] = {0}; double spd = 0.0, fps = 0.0, fms = 0.0; int rel = 0;
    ParseShared(baseStr, spd, rel, banner); ParseFrame(fps, fms);
    static double holdSpd = 0.0; static ULONGLONG holdTick = 0; ULONGLONG now = GetTickCount64();
    if (spd >= holdSpd || now - holdTick > 1500) { holdSpd = spd; holdTick = now; }
    SetBkMode(mem, TRANSPARENT);
    HFONT fnt = CreateFontA(15, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET, 0, 0, NONANTIALIASED_QUALITY, FIXED_PITCH, "Consolas");
    HFONT oldF = (HFONT)SelectObject(mem, fnt); SetTextColor(mem, g_accent);
    const char* hdr = "OpenMW_NativeLoader v1.9.0 [F7 Toggle]"; TextOutA(mem, 10, 8, hdr, (int)strlen(hdr));
    char line1[128], line2[128]; snprintf(line1, sizeof(line1), "FPS: %.1f (%.2fms) | Base: %s | Rel: %d", fps, fms, baseStr, rel); snprintf(line2, sizeof(line2), "Flick: %5.0f px/s (Peak %4.0f)", spd, holdSpd);
    SetTextColor(mem, RGB(230, 240, 250)); TextOutA(mem, 10, 28, line1, (int)strlen(line1)); TextOutA(mem, 10, 48, line2, (int)strlen(line2));
    const int bx = 250, bw = 134; int barW = (int)((spd > 4000.0 ? 4000.0 : spd) / 4000.0 * bw); int peakX = bx + (int)((holdSpd > 4000.0 ? 4000.0 : holdSpd) / 4000.0 * (bw - 2));
    RECT barBg{ bx, 50, bx + bw, 62 }, barFg{ bx, 50, bx + barW, 62 }, peakMk{ peakX, 49, peakX + 2, 63 };
    HBRUSH b1 = CreateSolidBrush(RGB(35, 45, 60)), b2 = CreateSolidBrush(spd > 900.0 ? RGB(80, 240, 140) : g_accent), b3 = CreateSolidBrush(RGB(255, 255, 255));
    FillRect(mem, &barBg, b1); FillRect(mem, &barFg, b2); if (holdSpd > 50.0) FillRect(mem, &peakMk, b3); DeleteObject(b1); DeleteObject(b2); DeleteObject(b3);
    RECT gBg{ 10, 70, 384, 96 }; HBRUSH gb = CreateSolidBrush(RGB(20, 26, 36)); FillRect(mem, &gBg, gb); DeleteObject(gb);
    HBRUSH gHi = CreateSolidBrush(RGB(80, 240, 140)), gMid = CreateSolidBrush(RGB(255, 195, 65)), gLo = CreateSolidBrush(RGB(245, 85, 85));
    for (int i = 0; i < 60; ++i) { double v = g_fpsHist[(g_fpsIdx + i) % 60]; if (v <= 0.1) continue; int h = (int)((v > 120.0 ? 120.0 : v) / 120.0 * 22.0); if (h < 2) h = 2; int sx = 14 + i * 6; RECT sBar{ sx, 94 - h, sx + 4, 94 }; FillRect(mem, &sBar, v >= 58.0 ? gHi : (v >= 35.0 ? gMid : gLo)); }
    DeleteObject(gHi); DeleteObject(gMid); DeleteObject(gLo);
    if (banner[0]) { SetTextColor(mem, RGB(255, 220, 95)); TextOutA(mem, 10, 102, banner, (int)strlen(banner)); }
    SelectObject(mem, oldF); DeleteObject(fnt);
    if (px) { for (int i = 0; i < W * H; ++i) { uint32_t c = px[i] & 0x00FFFFFF; uint32_t a = (c == 0x000E1218) ? 225u : 255u; px[i] = (a << 24) | ((((c >> 16) & 0xFF) * a / 255u) << 16) | ((((c >> 8) & 0xFF) * a / 255u) << 8) | ((c & 0xFF) * a / 255u); } }
    POINT dst{x, y}, src{0, 0}; SIZE sz{W, H}; BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA}; UpdateLayeredWindow(hwnd, scr, &dst, &sz, mem, &src, 0, &bf, ULW_ALPHA);
    SelectObject(mem, oldBmp); DeleteObject(bmp); DeleteDC(mem); ReleaseDC(nullptr, scr);
}
static LRESULT CALLBACK OvProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) { return (msg == WM_NCHITTEST) ? HTTRANSPARENT : DefWindowProcA(hwnd, msg, wp, lp); }
static DWORD WINAPI OverlayThread(LPVOID) {
    WNDCLASSA wc{}; wc.lpfnWndProc = OvProc; wc.hInstance = GetModuleHandleA(nullptr); wc.lpszClassName = "OpenMW_NativeOverlayULW"; RegisterClassA(&wc);
    g_ovWnd = CreateWindowExA(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName, "OpenMW Native Overlay", WS_POPUP, 24, 24, 396, 126, nullptr, nullptr, wc.hInstance, nullptr);
    g_kbHook = SetWindowsHookExA(WH_KEYBOARD_LL, LowLevelKb, GetModuleHandleA(nullptr), 0);
    uint64_t lastPaint = 0; bool wasShown = false;
    while (g_run.load()) {
        HWND game = FindOpenMWWindow(); bool show = g_visible.load() && (game != nullptr);
        if (show) { POINT pt{ g_ovPosX, g_ovPosY }; ClientToScreen(game, &pt); if (!wasShown) { ShowWindow(g_ovWnd, SW_SHOWNOACTIVATE); wasShown = true; } SetWindowPos(g_ovWnd, HWND_TOPMOST, pt.x, pt.y, 396, 126, SWP_NOACTIVATE | SWP_NOSIZE); if (GetTickCount64() - lastPaint >= 33) { RenderLayered(g_ovWnd, pt.x, pt.y); lastPaint = GetTickCount64(); } }
        else if (wasShown) { ShowWindow(g_ovWnd, SW_HIDE); wasShown = false; }
        MSG msg{}; while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); } Sleep(10);
    }
    if (g_kbHook) { UnhookWindowsHookEx(g_kbHook); g_kbHook = nullptr; } if (g_ovWnd) { DestroyWindow(g_ovWnd); g_ovWnd = nullptr; } UnregisterClassA("OpenMW_NativeOverlayULW", wc.hInstance); return 0;
}
extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) { g_api = api; g_run.store(true); g_th = CreateThread(nullptr, 0, OverlayThread, nullptr, 0, nullptr); return true; }
extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() { g_run.store(false); if (g_th) { WaitForSingleObject(g_th, 1000); CloseHandle(g_th); g_th = nullptr; } }