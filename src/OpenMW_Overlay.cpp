#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <atomic>
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;
static std::atomic<bool> g_run{false};
static std::atomic<bool> g_visible{true};
static HANDLE g_th = nullptr;
static HWND g_ovWnd = nullptr;

static HWND FindOpenMWWindow() {
    HWND best = nullptr;
    DWORD pid = GetCurrentProcessId();
    for (HWND h = GetTopWindow(nullptr); h; h = GetNextWindow(h, GW_HWNDNEXT)) {
        DWORD wp = 0; GetWindowThreadProcessId(h, &wp);
        if (wp == pid && IsWindowVisible(h) && h != g_ovWnd) {
            RECT rc{}; GetClientRect(h, &rc);
            if (rc.right - rc.left >= 640 && rc.bottom - rc.top >= 480) { best = h; break; }
        }
    }
    return best;
}

static int g_lastOvTog = -1, g_ovPosX = 18, g_ovPosY = 18; static COLORREF g_accent = RGB(64, 180, 255); static void ParseFrame(double& fpsOut, double& msOut) { HANDLE hf = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\OpenMW_EngineFrame"); if (!hf) return; if (const char* p = (const char*)MapViewOfFile(hf, FILE_MAP_READ, 0, 0, 512)) { if (const char* s = strstr(p, "realFps=")) fpsOut = atof(s + 8); if (const char* s = strstr(p, "frameMs=")) msOut = atof(s + 8); UnmapViewOfFile(p); } CloseHandle(hf); } static void ParseShared(char* baseOut, double& peakSpd, uint64_t& qpcUs, int& reloads, char* bannerOut) {
    HANDLE hm = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\OpenMW_NativeBridge");
    if (!hm) return;
    const char* p = (const char*)MapViewOfFile(hm, FILE_MAP_READ, 0, 0, 4096);
    if (p) {
        if (const char* s = strstr(p, "exeBase=")) sscanf(s + 8, "%31s", baseOut);
        if (const char* s = strstr(p, "mousePeakSpd=")) peakSpd = atof(s + 13);
        if (const char* s = strstr(p, "qpcUs=")) qpcUs = _strtoui64(s + 6, nullptr, 10);
        if (const char* s = strstr(p, "reloadCount=")) reloads = atoi(s + 12); if (const char* s = strstr(p, "ovX=")) g_ovPosX = atoi(s + 4); if (const char* s = strstr(p, "ovY=")) g_ovPosY = atoi(s + 4); if (const char* s = strstr(p, "ovColor=")) { unsigned int rgb = 0; if (sscanf(s + 8, "%x", &rgb) == 1) g_accent = RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF); } if (const char* s = strstr(p, "ovToggle=")) { int t = atoi(s + 9); if (g_lastOvTog != -1 && t != g_lastOvTog) g_visible.store(!g_visible.load()); g_lastOvTog = t; } if (const char* s = strstr(p, "ovBanner=")) { const char* e = strpbrk(s + 9, "\r\n"); size_t n = e ? (size_t)(e - (s + 9)) : strlen(s + 9); if (n > 95) n = 95; memcpy(bannerOut, s + 9, n); bannerOut[n] = 0; }
        UnmapViewOfFile(p);
    }
    CloseHandle(hm);
}

static LRESULT CALLBACK OvProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps{}; HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc{}; GetClientRect(hwnd, &rc);
        HBRUSH bg = CreateSolidBrush(RGB(14, 18, 24));
        FillRect(hdc, &rc, bg); DeleteObject(bg);
        HPEN pen = CreatePen(PS_SOLID, 1, g_accent);
        SelectObject(hdc, pen); SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, 0, 0, rc.right, rc.bottom); DeleteObject(pen);

        char baseStr[32] = "0x0", banner[96] = {0}; double spd = 0.0, fps = 0.0, fms = 0.0; uint64_t qpc = 0; int rel = 0; ParseShared(baseStr, spd, qpc, rel, banner); ParseFrame(fps, fms);

        SetBkMode(hdc, TRANSPARENT);
        HFONT fnt = CreateFontA(15, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, "Consolas");
        HFONT oldF = (HFONT)SelectObject(hdc, fnt);
        SetTextColor(hdc, g_accent);
        TextOutA(hdc, 10, 8, "OpenMW_NativeLoader v0.9-wip [F7 Toggle]", 41);

        char line1[128], line2[128];
        snprintf(line1, sizeof(line1), "FPS: %.1f (%.2fms) | Base: %s | Rel: %d", fps, fms, baseStr, rel);
        snprintf(line2, sizeof(line2), "Flick Vel: %6.0f px/s", spd);
        SetTextColor(hdc, RGB(220, 230, 240));
        TextOutA(hdc, 10, 28, line1, (int)strlen(line1));
        TextOutA(hdc, 10, 48, line2, (int)strlen(line2));

        int barW = (int)((spd > 4000.0 ? 4000.0 : spd) / 4000.0 * 160.0);
        RECT barBg{ 195, 50, 355, 62 }, barFg{ 195, 50, 195 + barW, 62 };
        HBRUSH b1 = CreateSolidBrush(RGB(35, 45, 60)), b2 = CreateSolidBrush(spd > 900.0 ? RGB(80, 240, 140) : g_accent);
        FillRect(hdc, &barBg, b1); FillRect(hdc, &barFg, b2);
        DeleteObject(b1); DeleteObject(b2);

        if (banner[0]) { SetTextColor(hdc, RGB(255, 220, 95)); TextOutA(hdc, 10, 68, banner, (int)strlen(banner)); } SelectObject(hdc, oldF); DeleteObject(fnt);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static DWORD WINAPI OverlayThread(LPVOID) {
    WNDCLASSA wc{}; wc.lpfnWndProc = OvProc; wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "OpenMW_NativeOverlayClass";
    RegisterClassA(&wc);

    g_ovWnd = CreateWindowExA(WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        wc.lpszClassName, "OpenMW Native Overlay", WS_POPUP, 24, 24, 370, 92, nullptr, nullptr, wc.hInstance, nullptr);
    if (g_api && g_api->Log) g_api->Log("[OpenMW_Overlay] Created HUD HWND=0x%p", g_ovWnd);

    uint64_t lastPaint = 0;
    while (g_run.load()) {
        if (GetAsyncKeyState(VK_F7) & 1) g_visible.store(!g_visible.load());
        HWND fg = GetForegroundWindow(); DWORD fpid = 0; if (fg && fg != g_ovWnd) GetWindowThreadProcessId(fg, &fpid); HWND game = (fpid == GetCurrentProcessId()) ? fg : nullptr; bool show = g_visible.load() && (game != nullptr);
        if (show) {
            DWORD gTid = GetWindowThreadProcessId(game, nullptr); AttachThreadInput(GetCurrentThreadId(), gTid, TRUE); SetWindowLongPtrA(g_ovWnd, GWLP_HWNDPARENT, (LONG_PTR)game); AttachThreadInput(GetCurrentThreadId(), gTid, FALSE); POINT pt{ g_ovPosX, g_ovPosY }; ClientToScreen(game, &pt);
            SetWindowPos(g_ovWnd, HWND_TOPMOST, pt.x, pt.y, 370, 92, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            if (GetTickCount64() - lastPaint >= 33) { ShowWindow(g_ovWnd, SW_SHOWNOACTIVATE); InvalidateRect(g_ovWnd, nullptr, FALSE); UpdateWindow(g_ovWnd); lastPaint = GetTickCount64(); }
        } else {
            ShowWindow(g_ovWnd, SW_HIDE);
        }
        MSG msg{};
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
        Sleep(10);
    }
    if (g_ovWnd) { DestroyWindow(g_ovWnd); g_ovWnd = nullptr; }
    UnregisterClassA("OpenMW_NativeOverlayClass", wc.hInstance);
    return 0;
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api; g_run.store(true);
    g_th = CreateThread(nullptr, 0, OverlayThread, nullptr, 0, nullptr);
    if (g_api && g_api->Log) g_api->Log("[OpenMW_Overlay] Native Win32 click-through HUD initialized (F7 toggle).");
    return true;
}
extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() {
    g_run.store(false);
    if (g_th) { WaitForSingleObject(g_th, 1000); CloseHandle(g_th); g_th = nullptr; }
}