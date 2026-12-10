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
static std::atomic<bool> g_run{false}, g_visible{true}, g_togLogged{true};
static std::atomic<int> g_themeIdx{0}, g_cornerIdx{0};
static HANDLE g_th = nullptr; static HWND g_ovWnd = nullptr; static HHOOK g_kbHook = nullptr;
static int g_lastOvTog = -1, g_ovPosX = 18, g_ovPosY = 18, g_fpsIdx = 0;
static COLORREF g_accent = RGB(64, 180, 255); static double g_fpsHist[60]{};
static const COLORREF kThemes[5] = { RGB(64,180,255), RGB(245,195,65), RGB(80,240,140), RGB(245,85,95), RGB(185,120,255) };
static LRESULT CALLBACK LowLevelKb(int code, WPARAM wp, LPARAM lp) {
    static bool f7=false, f8=false, f9=false;
    if (code == HC_ACTION) {
        KBDLLHOOKSTRUCT* kb = (KBDLLHOOKSTRUCT*)lp;
        bool isUp = (wp == WM_KEYUP || wp == WM_SYSKEYUP || (kb->flags & LLKHF_UP) != 0);
        if (kb && kb->vkCode == VK_F7) { if (!isUp && !f7) { f7=true; g_visible.store(!g_visible.load()); g_togLogged.store(false); } else if (isUp) f7=false; }
        if (kb && kb->vkCode == VK_F8) { if (!isUp && !f8) { f8=true; int n=(g_themeIdx.load()+1)%5; g_themeIdx.store(n); g_accent=kThemes[n]; } else if (isUp) f8=false; }
        if (kb && kb->vkCode == VK_F9) { if (!isUp && !f9) { f9=true; g_cornerIdx.store((g_cornerIdx.load()+1)%4); } else if (isUp) f9=false; }
    }
    return CallNextHookEx(g_kbHook, code, wp, lp);
}
static HWND FindOpenMWWindow() {
    for (HWND h = GetTopWindow(nullptr); h; h = GetNextWindow(h, GW_HWNDNEXT)) {
        if (h == g_ovWnd || !IsWindowVisible(h) || IsIconic(h)) continue;
        DWORD wp = 0; GetWindowThreadProcessId(h, &wp);
        if (wp == GetCurrentProcessId()) { RECT rc{}; GetClientRect(h, &rc); if (rc.right - rc.left >= 640 && rc.bottom - rc.top >= 480) return h; }
    }
    return nullptr;
}
static void ParseFrame(double& fpsOut, double& msOut) {
    static ULONGLONG prevFrames = 0, prevTick = 0; static double lastFps = 0.0, lastMs = 0.0;
    ULONGLONG curTick = GetTickCount64(); bool gotEngine = false; char logDir[MAX_PATH]{};
    if (GetEnvironmentVariableA("USERPROFILE", logDir, MAX_PATH)) {
        char fpath[MAX_PATH]{}; snprintf(fpath, MAX_PATH, "%s\\OneDrive\\Documents\\My Games\\OpenMW\\OpenMW_NativeBridge\\engine_fps.txt", logDir);
        WIN32_FILE_ATTRIBUTE_DATA fad{};
        if (GetFileAttributesExA(fpath, GetFileExInfoStandard, &fad)) {
            ULARGE_INTEGER ft{}; ft.LowPart = fad.ftLastWriteTime.dwLowDateTime; ft.HighPart = fad.ftLastWriteTime.dwHighDateTime;
            FILETIME nowFt{}; GetSystemTimeAsFileTime(&nowFt);
            ULARGE_INTEGER nft{}; nft.LowPart = nowFt.dwLowDateTime; nft.HighPart = nowFt.dwHighDateTime;
            if (nft.QuadPart >= ft.QuadPart && (nft.QuadPart - ft.QuadPart) < 15000000ULL) {
                if (FILE* f = fopen(fpath, "rb")) { double ef = 0, em = 0; if (fscanf(f, "%lf %lf", &ef, &em) == 2 && ef > 1.0) { lastFps = ef; lastMs = em; gotEngine = true; } fclose(f); }
            }
        }
    }
    if (!gotEngine) {
        DWM_TIMING_INFO ti{}; ti.cbSize = sizeof(ti);
        if (SUCCEEDED(DwmGetCompositionTimingInfo(nullptr, &ti)) && prevTick > 0 && curTick > prevTick && ti.cFrameConfirmed >= prevFrames) {
            double dt = (double)(curTick - prevTick) / 1000.0, df = (double)(ti.cFrameConfirmed - prevFrames);
            if (df > 0.0 && dt > 0.05) { lastFps = df / dt; lastMs = 1000.0 / lastFps; }
        }
        if (curTick - prevTick >= 250) { prevFrames = ti.cFrameConfirmed; }
    }
    if (curTick - prevTick >= 250) { prevTick = curTick; if (lastFps > 0.5) { g_fpsHist[g_fpsIdx % 60] = lastFps; g_fpsIdx++; } }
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
        if (const char* s = strstr(p, "ovColor=")) { static unsigned int lastRgb = 0x40B4FF; unsigned int rgb = 0; if (sscanf(s + 8, "%x", &rgb) == 1 && rgb != lastRgb) { lastRgb = rgb; g_accent = RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF); } }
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
    const char* hdr = "OpenMW_NativeLoader v1.9.3 [F7/F8/F9]"; TextOutA(mem, 10, 8, hdr, (int)strlen(hdr));
    char line1[128], line2[128]; snprintf(line1, sizeof(line1), "FPS: %.1f (%.2fms) | Base: %s | Rel: %d", fps, fms, baseStr, rel); snprintf(line2, sizeof(line2), "Flick: %5.0f px/s (Peak %4.0f)", spd, holdSpd);
    SetTextColor(mem, RGB(230, 240, 250)); TextOutA(mem, 10, 28, line1, (int)strlen(line1)); TextOutA(mem, 10, 48, line2, (int)strlen(line2));
    const int bx = 250, bw = 134; int barW = (int)((spd > 4000.0 ? 4000.0 : spd) / 4000.0 * bw); int peakX = bx + (int)((holdSpd > 4000.0 ? 4000.0 : holdSpd) / 4000.0 * (bw - 2));
    RECT barBg{ bx, 50, bx + bw, 62 }, barFg{ bx, 50, bx + barW, 62 }, peakMk{ peakX, 49, peakX + 2, 63 };
    HBRUSH b1 = CreateSolidBrush(RGB(35, 45, 60)), b2 = CreateSolidBrush(spd > 900.0 ? RGB(80, 240, 140) : g_accent), b3 = CreateSolidBrush(RGB(255, 255, 255));
    FillRect(mem, &barBg, b1); FillRect(mem, &barFg, b2); if (holdSpd > 50.0) FillRect(mem, &peakMk, b3); DeleteObject(b1); DeleteObject(b2); DeleteObject(b3);
    RECT gBg{ 10, 70, 384, 96 }; HBRUSH gb = CreateSolidBrush(RGB(20, 26, 36)); FillRect(mem, &gBg, gb); DeleteObject(gb);
    HBRUSH gHi = CreateSolidBrush(RGB(80, 240, 140)), gMid = CreateSolidBrush(RGB(255, 195, 65)), gLo = CreateSolidBrush(RGB(245, 85, 85));
    for (int i = 0; i < 60; ++i) { double v = g_fpsHist[(g_fpsIdx + i) % 60]; if (v <= 0.1) continue; int h = (int)((v > 75.0 ? 75.0 : v) / 75.0 * 22.0); if (h < 2) h = 2; int sx = 14 + i * 6; RECT sBar{ sx, 94 - h, sx + 4, 94 }; FillRect(mem, &sBar, v >= 55.0 ? gHi : (v >= 35.0 ? gMid : gLo)); }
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
    // polled via GetAsyncKeyState
    uint64_t lastPaint = 0; bool wasShown = false;
    while (g_run.load()) { static bool a7=false,a8=false,a9=false; bool d7=(GetAsyncKeyState(VK_F7)&0x8000)!=0, d8=(GetAsyncKeyState(VK_F8)&0x8000)!=0, d9=(GetAsyncKeyState(VK_F9)&0x8000)!=0; if(d7&&!a7) g_visible.store(!g_visible.load()); a7=d7; if(d8&&!a8){int n=(g_themeIdx.load()+1)%5; g_themeIdx.store(n); g_accent=kThemes[n];} a8=d8; if(d9&&!a9) g_cornerIdx.store((g_cornerIdx.load()+1)%4); a9=d9;
        HWND game = FindOpenMWWindow(); bool show = g_visible.load() && (game != nullptr);
        if (show) { RECT rc{}; GetClientRect(game, &rc); int cw = rc.right - rc.left, ch = rc.bottom - rc.top; int c = g_cornerIdx.load(); int ox = (c == 1 || c == 2) ? (cw - 396 - g_ovPosX) : g_ovPosX; int oy = (c == 2 || c == 3) ? (ch - 126 - g_ovPosY) : g_ovPosY; POINT pt{ ox, oy }; ClientToScreen(game, &pt); SetWindowLongPtrA(g_ovWnd, GWLP_HWNDPARENT, (LONG_PTR)game); if (!wasShown) { ShowWindow(g_ovWnd, SW_SHOWNOACTIVATE); wasShown = true; } SetWindowPos(g_ovWnd, HWND_TOPMOST, pt.x, pt.y, 396, 126, SWP_NOACTIVATE | SWP_NOSIZE); if (GetTickCount64() - lastPaint >= 33) { RenderLayered(g_ovWnd, pt.x, pt.y); lastPaint = GetTickCount64(); } }
        else if (wasShown) { ShowWindow(g_ovWnd, SW_HIDE); wasShown = false; }
        MSG msg{}; while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); } Sleep(10);
    }
    if (g_kbHook) { UnhookWindowsHookEx(g_kbHook); g_kbHook = nullptr; } if (g_ovWnd) { DestroyWindow(g_ovWnd); g_ovWnd = nullptr; } UnregisterClassA("OpenMW_NativeOverlayULW", wc.hInstance); return 0;
}
extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) { g_api = api; g_run.store(true); g_th = CreateThread(nullptr, 0, OverlayThread, nullptr, 0, nullptr); return true; }
extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() { g_run.store(false); if (g_th) { WaitForSingleObject(g_th, 1000); CloseHandle(g_th); g_th = nullptr; } }
static void ParseFrame(double& fpsOut, double& msOut) {
    static ULONGLONG prevFrames = 0, prevTick = 0; static double lastFps = 0.0, lastMs = 0.0;
    ULONGLONG curTick = GetTickCount64(); bool gotEngine = false; char logDir[MAX_PATH]{};
    if (GetEnvironmentVariableA("USERPROFILE", logDir, MAX_PATH)) {
        char fpath[MAX_PATH]{}; snprintf(fpath, MAX_PATH, "%s\\OneDrive\\Documents\\My Games\\OpenMW\\OpenMW_NativeBridge\\engine_fps.txt", logDir);
        WIN32_FILE_ATTRIBUTE_DATA fad{};
        if (GetFileAttributesExA(fpath, GetFileExInfoStandard, &fad)) {
            ULARGE_INTEGER ft{}; ft.LowPart = fad.ftLastWriteTime.dwLowDateTime; ft.HighPart = fad.ftLastWriteTime.dwHighDateTime;
            FILETIME nowFt{}; GetSystemTimeAsFileTime(&nowFt);
            ULARGE_INTEGER nft{}; nft.LowPart = nowFt.dwLowDateTime; nft.HighPart = nowFt.dwHighDateTime;
            if (nft.QuadPart >= ft.QuadPart && (nft.QuadPart - ft.QuadPart) < 15000000ULL) {
                if (FILE* f = fopen(fpath, "rb")) { double ef = 0, em = 0; if (fscanf(f, "%lf %lf", &ef, &em) == 2 && ef > 1.0) { lastFps = ef; lastMs = em; gotEngine = true; } fclose(f); }
            }
        }
    }
    if (!gotEngine) {
        DWM_TIMING_INFO ti{}; ti.cbSize = sizeof(ti);
        if (SUCCEEDED(DwmGetCompositionTimingInfo(nullptr, &ti)) && prevTick > 0 && curTick > prevTick && ti.cFrameConfirmed >= prevFrames) {
            double dt = (double)(curTick - prevTick) / 1000.0, df = (double)(ti.cFrameConfirmed - prevFrames);
            if (df > 0.0 && dt > 0.05) { lastFps = df / dt; lastMs = 1000.0 / lastFps; }
        }
        if (curTick - prevTick >= 250) { prevFrames = ti.cFrameConfirmed; }
    }
    if (curTick - prevTick >= 250) { prevTick = curTick; if (lastFps > 0.5) { g_fpsHist[g_fpsIdx % 60] = lastFps; g_fpsIdx++; } }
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
        if (const char* s = strstr(p, "ovColor=")) { static unsigned int lastRgb = 0x40B4FF; unsigned int rgb = 0; if (sscanf(s + 8, "%x", &rgb) == 1 && rgb != lastRgb) { lastRgb = rgb; g_accent = RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF); } }
        if (const char* s = strstr(p, "ovToggle=")) { int t = atoi(s + 9); if (g_lastOvTog != -1 && t != g_lastOvTog) { g_visible.store(!g_visible.load()); SaveConfig(); } g_lastOvTog = t; }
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
    const char* hdr = "OpenMW_NativeLoader v1.10.0 [F7/F8/F9]"; TextOutA(mem, 10, 8, hdr, (int)strlen(hdr));
    char line1[128], line2[128]; snprintf(line1, sizeof(line1), "FPS: %.1f (%.2fms) | Base: %s | Rel: %d", fps, fms, baseStr, rel); snprintf(line2, sizeof(line2), "Flick: %5.0f px/s (Peak %4.0f)", spd, holdSpd);
    SetTextColor(mem, RGB(230, 240, 250)); TextOutA(mem, 10, 28, line1, (int)strlen(line1)); TextOutA(mem, 10, 48, line2, (int)strlen(line2));
    const int bx = 250, bw = 134; int barW = (int)((spd > 4000.0 ? 4000.0 : spd) / 4000.0 * bw); int peakX = bx + (int)((holdSpd > 4000.0 ? 4000.0 : holdSpd) / 4000.0 * (bw - 2));
    RECT barBg{ bx, 50, bx + bw, 62 }, barFg{ bx, 50, bx + barW, 62 }, peakMk{ peakX, 49, peakX + 2, 63 };
    HBRUSH b1 = CreateSolidBrush(RGB(35, 45, 60)), b2 = CreateSolidBrush(spd > 900.0 ? RGB(80, 240, 140) : g_accent), b3 = CreateSolidBrush(RGB(255, 255, 255));
    FillRect(mem, &barBg, b1); FillRect(mem, &barFg, b2); if (holdSpd > 50.0) FillRect(mem, &peakMk, b3); DeleteObject(b1); DeleteObject(b2); DeleteObject(b3);
    RECT gBg{ 10, 70, 384, 96 }; HBRUSH gb = CreateSolidBrush(RGB(20, 26, 36)); FillRect(mem, &gBg, gb); DeleteObject(gb);
    HBRUSH gHi = CreateSolidBrush(RGB(80, 240, 140)), gMid = CreateSolidBrush(RGB(255, 195, 65)), gLo = CreateSolidBrush(RGB(245, 85, 85));
    for (int i = 0; i < 60; ++i) { double v = g_fpsHist[(g_fpsIdx + i) % 60]; if (v <= 0.1) continue; int h = (int)((v > 75.0 ? 75.0 : v) / 75.0 * 22.0); if (h < 2) h = 2; int sx = 14 + i * 6; RECT sBar{ sx, 94 - h, sx + 4, 94 }; FillRect(mem, &sBar, v >= 55.0 ? gHi : (v >= 35.0 ? gMid : gLo)); }
    DeleteObject(gHi); DeleteObject(gMid); DeleteObject(gLo);
    if (banner[0]) { SetTextColor(mem, RGB(255, 220, 95)); TextOutA(mem, 10, 102, banner, (int)strlen(banner)); }
    SelectObject(mem, oldF); DeleteObject(fnt);
    if (px) { for (int i = 0; i < W * H; ++i) { uint32_t c = px[i] & 0x00FFFFFF; uint32_t a = (c == 0x000E1218) ? 225u : 255u; px[i] = (a << 24) | ((((c >> 16) & 0xFF) * a / 255u) << 16) | ((((c >> 8) & 0xFF) * a / 255u) << 8) | ((c & 0xFF) * a / 255u); } }
    POINT dst{x, y}, src{0, 0}; SIZE sz{W, H}; BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA}; UpdateLayeredWindow(hwnd, scr, &dst, &sz, mem, &src, 0, &bf, ULW_ALPHA);
    SelectObject(mem, oldBmp); DeleteObject(bmp); DeleteDC(mem); ReleaseDC(nullptr, scr);
}
static LRESULT CALLBACK OvProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) { return (msg == WM_NCHITTEST) ? HTTRANSPARENT : DefWindowProcA(hwnd, msg, wp, lp); }
static DWORD WINAPI OverlayThread(LPVOID) {
    LoadConfig();
    WNDCLASSA wc{}; wc.lpfnWndProc = OvProc; wc.hInstance = GetModuleHandleA(nullptr); wc.lpszClassName = "OpenMW_NativeOverlayULW"; RegisterClassA(&wc);
    g_ovWnd = CreateWindowExA(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName, "OpenMW Native Overlay", WS_POPUP, 24, 24, 396, 126, nullptr, nullptr, wc.hInstance, nullptr);
    uint64_t lastPaint = 0; bool wasShown = false;
    while (g_run.load()) {
        static bool a7=false,a8=false,a9=false; bool d7=(GetAsyncKeyState(VK_F7)&0x8000)!=0, d8=(GetAsyncKeyState(VK_F8)&0x8000)!=0, d9=(GetAsyncKeyState(VK_F9)&0x8000)!=0;
        if(d7&&!a7){ g_visible.store(!g_visible.load()); SaveConfig(); } a7=d7;
        if(d8&&!a8){ int n=(g_themeIdx.load()+1)%5; g_themeIdx.store(n); g_accent=kThemes[n]; SaveConfig(); } a8=d8;
        if(d9&&!a9){ g_cornerIdx.store((g_cornerIdx.load()+1)%4); SaveConfig(); } a9=d9;
        HWND game = FindOpenMWWindow(); bool show = g_visible.load() && (game != nullptr);
        if (show) { RECT rc{}; GetClientRect(game, &rc); int cw = rc.right - rc.left, ch = rc.bottom - rc.top; int c = g_cornerIdx.load(); int ox = (c == 1 || c == 2) ? (cw - 396 - g_ovPosX) : g_ovPosX; int oy = (c == 2 || c == 3) ? (ch - 126 - g_ovPosY) : g_ovPosY; POINT pt{ ox, oy }; ClientToScreen(game, &pt); SetWindowLongPtrA(g_ovWnd, GWLP_HWNDPARENT, (LONG_PTR)game); if (!wasShown) { ShowWindow(g_ovWnd, SW_SHOWNOACTIVATE); wasShown = true; } SetWindowPos(g_ovWnd, HWND_TOPMOST, pt.x, pt.y, 396, 126, SWP_NOACTIVATE | SWP_NOSIZE); if (GetTickCount64() - lastPaint >= 33) { RenderLayered(g_ovWnd, pt.x, pt.y); lastPaint = GetTickCount64(); } }
        else if (wasShown) { ShowWindow(g_ovWnd, SW_HIDE); wasShown = false; }
        MSG msg{}; while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); } Sleep(10);
    }
    if (g_ovWnd) { DestroyWindow(g_ovWnd); g_ovWnd = nullptr; } UnregisterClassA("OpenMW_NativeOverlayULW", wc.hInstance); return 0;
}
extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) { g_api = api; g_run.store(true); g_th = CreateThread(nullptr, 0, OverlayThread, nullptr, 0, nullptr); return true; }
extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() { g_run.store(false); if (g_th) { WaitForSingleObject(g_th, 1000); CloseHandle(g_th); g_th = nullptr; } }