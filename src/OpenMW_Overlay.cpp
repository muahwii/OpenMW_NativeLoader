#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dwmapi.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <atomic>
#include <string>
#include "openmw_native_api.h"
static const OpenMWPluginAPI* g_api = nullptr;
static std::atomic<bool> g_run{false}, g_visible{true}, g_mini{false}, g_recCsv{false};
static std::atomic<int> g_themeIdx{0}, g_cornerIdx{0};
static HANDLE g_th = nullptr; static HWND g_ovWnd = nullptr;
static int g_lastOvTog = -1, g_ovPosX = 18, g_ovPosY = 18, g_fpsIdx = 0, g_vkTog = VK_F7, g_vkThm = VK_F8, g_vkCor = VK_F12, g_vkMin = VK_F10, g_vkRec = VK_F11, g_vkBind = 0; static char g_bindCmd[128] = "";
static COLORREF g_accent = RGB(64, 180, 255); static double g_fpsHist[60]{};
static const COLORREF kThemes[5] = { RGB(64,180,255), RGB(245,195,65), RGB(80,240,140), RGB(245,85,95), RGB(185,120,255) };
static uint64_t g_cfgMtime = 0; static char g_widKey[64] = "customPluginLastReply", g_widLbl[48] = "Plugin", g_widKey2[64] = "", g_widLbl2[48] = "Slot2"; static double g_widMax = 0.0, g_widMax2 = 0.0; static int g_showToast = 1; static uint32_t g_lastToastSeq = 0; static ULONGLONG g_toastTick = 0; static char g_toastTxt[96]{};
static void GetCfgPath(char* out, size_t sz) { GetModuleFileNameA(nullptr, out, (DWORD)sz); if (char* sl = strrchr(out, 92)) strcpy(sl + 1, "OpenMW_Plugins\\overlay_config.ini"); }
static uint64_t GetCfgMtime(const char* cfg) { WIN32_FILE_ATTRIBUTE_DATA fad{}; if (!GetFileAttributesExA(cfg, GetFileExInfoStandard, &fad)) return 0; ULARGE_INTEGER ft{}; ft.LowPart = fad.ftLastWriteTime.dwLowDateTime; ft.HighPart = fad.ftLastWriteTime.dwHighDateTime; return ft.QuadPart; }
static void SaveConfig() { char cfg[MAX_PATH]{}; GetCfgPath(cfg, MAX_PATH); if (FILE* f = fopen(cfg, "wb")) { fprintf(f, "visible=%d\r\ntheme=%d\r\ncorner=%d\r\nmini=%d\r\nkeyToggle=0x%X\r\nkeyTheme=0x%X\r\nkeyCorner=0x%X\r\nkeyMini=0x%X\r\nkeyRecord=0x%X\r\nwidgetKey=%s\r\nwidgetLabel=%s\r\nwidgetMax=%.0f\r\nwidgetKey2=%s\r\nwidgetLabel2=%s\r\nwidgetMax2=%.0f\r\nshowEventToast=%d\r\nbindKey=0x%X\r\nbindCmd=%s\r\n", g_visible.load()?1:0, g_themeIdx.load(), g_cornerIdx.load(), g_mini.load()?1:0, g_vkTog, g_vkThm, g_vkCor, g_vkMin, g_vkRec, g_widKey, g_widLbl, g_widMax, g_widKey2, g_widLbl2, g_widMax2, g_showToast, g_vkBind, g_bindCmd); fclose(f); g_cfgMtime = GetCfgMtime(cfg); } }
static void LoadConfig() { char cfg[MAX_PATH]{}; GetCfgPath(cfg, MAX_PATH); if (FILE* f = fopen(cfg, "rb")) { char buf[512]{}; size_t n = fread(buf, 1, sizeof(buf)-1, f); buf[n]=0; fclose(f); g_cfgMtime = GetCfgMtime(cfg); int v=1,t=0,c=0,m=0; unsigned int kt=0,kth=0,kc=0,km=0,kr=0,kb=0; if(const char* s=strstr(buf,"visible="))v=atoi(s+8); if(const char* s=strstr(buf,"showEventToast="))g_showToast=atoi(s+15); if(const char* s=strstr(buf,"theme="))t=atoi(s+6); if(const char* s=strstr(buf,"corner="))c=atoi(s+7); if(const char* s=strstr(buf,"mini="))m=atoi(s+5); if(const char* s=strstr(buf,"keyToggle="))sscanf(s+10,"%x",&kt); if(const char* s=strstr(buf,"keyTheme="))sscanf(s+9,"%x",&kth); if(const char* s=strstr(buf,"keyCorner="))sscanf(s+10,"%x",&kc); if(const char* s=strstr(buf,"keyMini="))sscanf(s+8,"%x",&km); if(const char* s=strstr(buf,"keyRecord="))sscanf(s+10,"%x",&kr); if(const char* s=strstr(buf,"bindKey="))sscanf(s+8,"%x",&kb); if(const char* s=strstr(buf,"bindCmd="))sscanf(s+8,"%127[^\r\n]",g_bindCmd); if(const char* s=strstr(buf,"widgetKey="))sscanf(s+10,"%63s",g_widKey); if(const char* s=strstr(buf,"widgetLabel="))sscanf(s+12,"%47[^\r\n]",g_widLbl); if(const char* s=strstr(buf,"widgetMax="))g_widMax=atof(s+10); if(const char* s=strstr(buf,"widgetKey2="))sscanf(s+11,"%63s",g_widKey2); if(const char* s=strstr(buf,"widgetLabel2="))sscanf(s+13,"%47[^\r\n]",g_widLbl2); if(const char* s=strstr(buf,"widgetMax2="))g_widMax2=atof(s+11); g_visible.store(v!=0); g_mini.store(m!=0); if(t>=0&&t<5){g_themeIdx.store(t);g_accent=kThemes[t];} if(c>=0&&c<4)g_cornerIdx.store(c); if(kt>0&&kt<255)g_vkTog=(int)kt; if(kth>0&&kth<255)g_vkThm=(int)kth; if(kc>0&&kc<255)g_vkCor=(int)kc; if(km>0&&km<255)g_vkMin=(int)km; if(kr>0&&kr<255)g_vkRec=(int)kr; g_vkBind=(kb>0&&kb<255)?(int)kb:0; } else { SaveConfig(); } }
static HWND FindOpenMWWindow() { for (HWND h = GetTopWindow(nullptr); h; h = GetNextWindow(h, GW_HWNDNEXT)) { if (h == g_ovWnd || !IsWindowVisible(h) || IsIconic(h)) continue; DWORD wp = 0; GetWindowThreadProcessId(h, &wp); if (wp == GetCurrentProcessId()) { RECT rc{}; GetClientRect(h, &rc); if (rc.right - rc.left >= 640 && rc.bottom - rc.top >= 480) return h; } } return nullptr; }
static void ParseFrame(double& fpsOut, double& msOut) {
    static ULONGLONG prevFrames = 0, prevTick = 0; static double lastFps = 0.0, lastMs = 0.0; ULONGLONG curTick = GetTickCount64(); bool gotEngine = false; char logDir[MAX_PATH]{};
    if (GetEnvironmentVariableA("USERPROFILE", logDir, MAX_PATH)) { char fpath[MAX_PATH]{}; snprintf(fpath, MAX_PATH, "%s\\OneDrive\\Documents\\My Games\\OpenMW\\OpenMW_NativeBridge\\engine_fps.txt", logDir); WIN32_FILE_ATTRIBUTE_DATA fad{}; if (GetFileAttributesExA(fpath, GetFileExInfoStandard, &fad)) { ULARGE_INTEGER ft{}; ft.LowPart = fad.ftLastWriteTime.dwLowDateTime; ft.HighPart = fad.ftLastWriteTime.dwHighDateTime; FILETIME nowFt{}; GetSystemTimeAsFileTime(&nowFt); ULARGE_INTEGER nft{}; nft.LowPart = nowFt.dwLowDateTime; nft.HighPart = nowFt.dwHighDateTime; if (nft.QuadPart >= ft.QuadPart && (nft.QuadPart - ft.QuadPart) < 15000000ULL) { if (FILE* f = fopen(fpath, "rb")) { double ef = 0, em = 0; if (fscanf(f, "%lf %lf", &ef, &em) == 2 && ef > 1.0) { lastFps = ef; lastMs = em; gotEngine = true; } fclose(f); } } } }
    if (!gotEngine) { DWM_TIMING_INFO ti{}; ti.cbSize = sizeof(ti); if (SUCCEEDED(DwmGetCompositionTimingInfo(nullptr, &ti)) && prevTick > 0 && curTick > prevTick && ti.cFrameConfirmed >= prevFrames) { double dt = (double)(curTick - prevTick) / 1000.0, df = (double)(ti.cFrameConfirmed - prevFrames); if (df > 0.0 && dt > 0.05) { lastFps = df / dt; lastMs = 1000.0 / lastFps; } } if (curTick - prevTick >= 250) prevFrames = ti.cFrameConfirmed; }
    if (curTick - prevTick >= 250) { prevTick = curTick; if (lastFps > 0.5) { g_fpsHist[g_fpsIdx % 60] = lastFps; g_fpsIdx++; } }
    fpsOut = lastFps; msOut = lastMs;
}
static void ParseShared(char* baseOut, double& peakSpd, int& reloads, int& ramOut, char* bannerOut) {
    HANDLE hm = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\OpenMW_NativeBridge"); if (!hm) return;
    if (const char* p = (const char*)MapViewOfFile(hm, FILE_MAP_READ, 0, 0, 4096)) {
        if (const char* s = strstr(p, "exeBase=")) sscanf(s + 8, "%31s", baseOut);
        if (const char* s = strstr(p, "mousePeakSpd=")) peakSpd = atof(s + 13);
        if (const char* s = strstr(p, "reloadCount=")) reloads = atoi(s + 12);
        if (const char* s = strstr(p, "ramMB=")) ramOut = atoi(s + 6);
        if (const char* s = strstr(p, "ovX=")) g_ovPosX = atoi(s + 4);
        if (const char* s = strstr(p, "ovY=")) g_ovPosY = atoi(s + 4);
        if (const char* s = strstr(p, "ovColor=")) { static unsigned int lastRgb = 0x40B4FF; unsigned int rgb = 0; if (sscanf(s + 8, "%x", &rgb) == 1 && rgb != lastRgb) { lastRgb = rgb; g_accent = RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF); } }
        if (const char* s = strstr(p, "ovToggle=")) { int t = atoi(s + 9); if (g_lastOvTog != -1 && t != g_lastOvTog) { g_visible.store(!g_visible.load()); SaveConfig(); } g_lastOvTog = t; }
        if (const char* s = strstr(p, "ovRec=")) { static int lastRec = -1; int r = atoi(s + 6); if (lastRec != -1 && r != lastRec) g_recCsv.store(r != 0); lastRec = r; }
        if (const char* s = strstr(p, "ovRecClear=")) { static unsigned int lastClr = 0; unsigned int cl = 0; if (sscanf(s + 11, "%u", &cl) == 1 && cl != lastClr) { lastClr = cl; char cp[MAX_PATH]{}; GetModuleFileNameA(nullptr, cp, MAX_PATH); if (char* sl = strrchr(cp, 92)) strcpy(sl + 1, "OpenMW_Plugins\\overlay_telemetry.csv"); if (FILE* f = fopen(cp, "wb")) { fprintf(f, "timestamp_ms,fps,frame_ms,ram_mb,flick_px_s\r\n"); fclose(f); } } }
        if (const char* s = strstr(p, "ovBanner=")) { const char* e = strpbrk(s + 9, "\r\n"); size_t n = e ? (size_t)(e - (s + 9)) : strlen(s + 9); if (n > 95) n = 95; memcpy(bannerOut, s + 9, n); bannerOut[n] = 0; }
        UnmapViewOfFile(p);
    }
    CloseHandle(hm);
}
static bool ReadStateKey(const char* p, const char* key, const char* lbl, double maxV, char* out, size_t outSz, double& pctOut) {
    out[0] = 0; pctOut = -1.0;
    if (!p || !key || !key[0]) return false;
    char pat[72]{}; snprintf(pat, sizeof(pat), "%s=", key);
    const char* cur = p;
    while (*cur) {
        if (strncmp(cur, pat, strlen(pat)) == 0) {
            const char* val = cur + strlen(pat);
            const char* e = strpbrk(val, "\r\n");
            size_t n = e ? (size_t)(e - val) : strlen(val);
            if (n > 64) n = 64;
            char vbuf[68]{}; memcpy(vbuf, val, n); vbuf[n] = 0;
            if (maxV > 0.0) {
                char* endp = nullptr; double num = strtod(vbuf, &endp);
                if (endp != vbuf) {
                    pctOut = num / maxV; if (pctOut < 0.0) pctOut = 0.0; if (pctOut > 1.0) pctOut = 1.0;
                    snprintf(out, outSz, "%s: %.0f/%.0f", lbl[0] ? lbl : key, num, maxV);
                    return true;
                }
            }
            snprintf(out, outSz, "%s: %s", lbl[0] ? lbl : key, vbuf);
            return true;
        }
        const char* nl = strchr(cur, '\n');
        if (!nl) break;
        cur = nl + 1;
    }
    return false;
}
static void AppendTelemetrySample(ULONGLONG nowMs, double fps, double fms, int ram, double spd) {
    static ULONGLONG lastSample = 0;
    if (!g_recCsv.load() || nowMs - lastSample < 250) return;
    lastSample = nowMs;
    char p[MAX_PATH]{}; GetModuleFileNameA(nullptr, p, MAX_PATH);
    if (char* sl = strrchr(p, 92)) strcpy(sl + 1, "OpenMW_Plugins\\overlay_telemetry.csv");
    bool needHdr = (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES);
    if (FILE* f = fopen(p, "ab")) {
        if (needHdr) fprintf(f, "timestamp_ms,fps,frame_ms,ram_mb,flick_px_s\r\n");
        fprintf(f, "%llu,%.2f,%.2f,%d,%.1f\r\n", (unsigned long long)nowMs, fps, fms, ram, spd);
        fclose(f);
    }
}
static void DrawWidgetSlot(HDC mem, int y, const char* txt, double pct) {
    SetTextColor(mem, g_accent); TextOutA(mem, 10, y, txt, (int)strlen(txt));
    if (pct >= 0.0) {
        const int bx = 250, bw = 134; int fw = (int)(pct * bw);
        RECT bg{ bx, y + 2, bx + bw, y + 13 }, fg{ bx, y + 2, bx + fw, y + 13 };
        HBRUSH b1 = CreateSolidBrush(RGB(35, 45, 60)), b2 = CreateSolidBrush(g_accent);
        FillRect(mem, &bg, b1); FillRect(mem, &fg, b2); DeleteObject(b1); DeleteObject(b2);
    }
}
static void RenderLayered(HWND hwnd, int x, int y, int W, int H, bool mini) {
    HDC scr = GetDC(nullptr), mem = CreateCompatibleDC(scr);
    BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    uint32_t* px = nullptr; HBITMAP bmp = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, (void**)&px, nullptr, 0); HBITMAP oldBmp = (HBITMAP)SelectObject(mem, bmp);
    static int s_lastHits = -1; static ULONGLONG s_combatUntil = 0; ULONGLONG now = GetTickCount64();
    if (HANDLE hm0 = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\OpenMW_PluginState")) {
        if (const char* sp0 = (const char*)MapViewOfFile(hm0, FILE_MAP_READ, 0, 0, 4096)) {
            if (const char* hk = strstr(sp0, "customPluginHits=")) {
                int ch = atoi(hk + 17);
                if (s_lastHits >= 0 && ch > s_lastHits) s_combatUntil = now + 2500;
                s_lastHits = ch;
            }
            UnmapViewOfFile(sp0);
        }
        CloseHandle(hm0);
    }
    bool inCombat = (now < s_combatUntil);
    COLORREF actAccent = inCombat ? RGB(255, 75, 85) : g_accent;
    RECT rc{0, 0, W, H}; HBRUSH bg = CreateSolidBrush(RGB(14, 18, 24)); FillRect(mem, &rc, bg); DeleteObject(bg);
    HPEN pen = CreatePen(PS_SOLID, 2, actAccent); SelectObject(mem, pen); SelectObject(mem, GetStockObject(NULL_BRUSH)); Rectangle(mem, 0, 0, W, H); DeleteObject(pen);
    char baseStr[32] = "0x0", banner[96] = {0}; double spd = 0.0, fps = 0.0, fms = 0.0; int rel = 0, ram = 0;
    ParseShared(baseStr, spd, rel, ram, banner); ParseFrame(fps, fms);
    static double holdSpd = 0.0; static ULONGLONG holdTick = 0;
    if (spd >= holdSpd || now - holdTick > 1500) { holdSpd = spd; holdTick = now; }
    SetBkMode(mem, TRANSPARENT);
    HFONT fnt = CreateFontA(15, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET, 0, 0, NONANTIALIASED_QUALITY, FIXED_PITCH, "Consolas");
    HFONT oldF = (HFONT)SelectObject(mem, fnt);
    if (mini) {
        char mline[128]; snprintf(mline, sizeof(mline), "FPS:%4.0f | %4.0fpx/s | %dMB [F10]", fps, spd, ram);
        SetTextColor(mem, actAccent); TextOutA(mem, 8, 6, mline, (int)strlen(mline));
    } else {
        SetTextColor(mem, actAccent); char hdr[96]{}; AppendTelemetrySample(now, fps, fms, ram, spd); snprintf(hdr, sizeof(hdr), "OpenMW_NativeLoader v2.21.0 [%s%sToast:%s]", inCombat ? "COMBAT|" : "", g_recCsv.load() ? "REC|" : "", g_showToast ? "ON" : "OFF"); TextOutA(mem, 10, 8, hdr, (int)strlen(hdr));
        char line1[128], line2[128]; snprintf(line1, sizeof(line1), "FPS:%4.1f (%.1fms) | %dMB | Rel:%d", fps, fms, ram, rel); snprintf(line2, sizeof(line2), "Flick: %5.0f px/s (Peak %4.0f)", spd, holdSpd);
        SetTextColor(mem, RGB(230, 240, 250)); TextOutA(mem, 10, 28, line1, (int)strlen(line1)); TextOutA(mem, 10, 48, line2, (int)strlen(line2));
        const int bx = 250, bw = 134; int barW = (int)((spd > 4000.0 ? 4000.0 : spd) / 4000.0 * bw); int peakX = bx + (int)((holdSpd > 4000.0 ? 4000.0 : holdSpd) / 4000.0 * (bw - 2));
        RECT barBg{ bx, 50, bx + bw, 62 }, barFg{ bx, 50, bx + barW, 62 }, peakMk{ peakX, 49, peakX + 2, 63 };
        HBRUSH b1 = CreateSolidBrush(RGB(35, 45, 60)), b2 = CreateSolidBrush(spd > 900.0 ? RGB(80, 240, 140) : g_accent), b3 = CreateSolidBrush(RGB(255, 255, 255));
        FillRect(mem, &barBg, b1); FillRect(mem, &barFg, b2); if (holdSpd > 50.0) FillRect(mem, &peakMk, b3); DeleteObject(b1); DeleteObject(b2); DeleteObject(b3);
        RECT gBg{ 10, 70, 384, 96 }; HBRUSH gb = CreateSolidBrush(RGB(20, 26, 36)); FillRect(mem, &gBg, gb); DeleteObject(gb);
        HBRUSH gHi = CreateSolidBrush(RGB(80, 240, 140)), gMid = CreateSolidBrush(RGB(255, 195, 65)), gLo = CreateSolidBrush(RGB(245, 85, 85));
        for (int i = 0; i < 60; ++i) { double v = g_fpsHist[(g_fpsIdx + i) % 60]; if (v <= 0.1) continue; int h = (int)((v > 75.0 ? 75.0 : v) / 75.0 * 22.0); if (h < 2) h = 2; int sx = 14 + i * 6; RECT sBar{ sx, 94 - h, sx + 4, 94 }; FillRect(mem, &sBar, v >= 55.0 ? gHi : (v >= 35.0 ? gMid : gLo)); }
        DeleteObject(gHi); DeleteObject(gMid); DeleteObject(gLo);
        char w1[128]{}, w2[128]{}; double p1 = -1.0, p2 = -1.0; if (HANDLE hm = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\OpenMW_PluginState")) { if (const char* sp = (const char*)MapViewOfFile(hm, FILE_MAP_READ, 0, 0, 4096)) { if (g_widKey[0]) ReadStateKey(sp, g_widKey, g_widLbl, g_widMax, w1, sizeof(w1), p1); else if (strstr(sp, "customPluginActive=1")) ReadStateKey(sp, "customPluginPings", "Plugin Pings", 10.0, w1, sizeof(w1), p1); if (g_widKey2[0]) ReadStateKey(sp, g_widKey2, g_widLbl2, g_widMax2, w2, sizeof(w2), p2); else if (strstr(sp, "customPluginActive=1")) ReadStateKey(sp, "customPluginHits", "Combat Hits", 25.0, w2, sizeof(w2), p2); UnmapViewOfFile(sp); } CloseHandle(hm); }         if (g_showToast) {
            if (HANDLE he = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\OpenMW_PluginEvent")) {
                if (const char* ep = (const char*)MapViewOfFile(he, FILE_MAP_READ, 0, 0, 4096)) {
                    const char* last = ep;
                    for (const char* p = ep; *p; ++p) if (*p == ';' && *(p + 1)) last = p + 1;
                    uint32_t sq = (uint32_t)strtoul(last, nullptr, 10);
                    if (sq > g_lastToastSeq) {
                        bool first = (g_lastToastSeq == 0);
                        g_lastToastSeq = sq;
                        if (!first) {
                            const char* p1 = strchr(last, '|');
                            const char* p2 = p1 ? strchr(p1 + 1, '|') : nullptr;
                            if (p1 && p2) {
                                std::string ch(p1 + 1, (size_t)(p2 - (p1 + 1)));
                                std::string py(p2 + 1);
                                while (!py.empty() && (py.back() == ';' || py.back() == '\r' || py.back() == '\n')) py.pop_back();
                                snprintf(g_toastTxt, sizeof(g_toastTxt), "[%s] %s", ch.c_str(), py.c_str());
                                g_toastTick = now;
                            }
                        }
                    }
                    UnmapViewOfFile(ep);
                }
                CloseHandle(he);
            }
        }
        if (banner[0]) { SetTextColor(mem, RGB(255, 220, 95)); TextOutA(mem, 10, 102, banner, (int)strlen(banner)); } else if (g_showToast && g_toastTxt[0] && (now - g_toastTick < 3000)) { SetTextColor(mem, RGB(120, 235, 255)); TextOutA(mem, 10, 102, g_toastTxt, (int)strlen(g_toastTxt)); } else if (w1[0]) { DrawWidgetSlot(mem, 102, w1, p1); } if (w2[0]) { DrawWidgetSlot(mem, 120, w2, p2); }
    }
    SelectObject(mem, oldF); DeleteObject(fnt);
    if (px) { for (int i = 0; i < W * H; ++i) { uint32_t c = px[i] & 0x00FFFFFF; uint32_t a = (c == 0x000E1218) ? 225u : 255u; px[i] = (a << 24) | ((((c >> 16) & 0xFF) * a / 255u) << 16) | ((((c >> 8) & 0xFF) * a / 255u) << 8) | ((c & 0xFF) * a / 255u); } }
    POINT dst{x, y}, src{0, 0}; SIZE sz{W, H}; BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA}; UpdateLayeredWindow(hwnd, scr, &dst, &sz, mem, &src, 0, &bf, ULW_ALPHA);
    SelectObject(mem, oldBmp); DeleteObject(bmp); DeleteDC(mem); ReleaseDC(nullptr, scr);
}
static void DispatchBoundCmd() {
    if (!g_bindCmd[0]) return;
    static uint32_t bSeq = 50000;
    HANDLE hm = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 4096, "Local\\OpenMW_PluginCmd");
    if (!hm) return;
    if (char* p = (char*)MapViewOfFile(hm, FILE_MAP_ALL_ACCESS, 0, 0, 4096)) {
        const char* bar = strchr(g_bindCmd, '|');
        if (bar) {
            std::string ch(g_bindCmd, (size_t)(bar - g_bindCmd));
            snprintf(p, 4096, "%u|%s|%s", ++bSeq, ch.c_str(), bar + 1);
        } else {
            snprintf(p, 4096, "%u|%s|", ++bSeq, g_bindCmd);
        }
        UnmapViewOfFile(p);
    }
    CloseHandle(hm);
}
static LRESULT CALLBACK OvProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) { return (msg == WM_NCHITTEST) ? HTTRANSPARENT : DefWindowProcA(hwnd, msg, wp, lp); }
static DWORD WINAPI OverlayThread(LPVOID) {
    LoadConfig();
    WNDCLASSA wc{}; wc.lpfnWndProc = OvProc; wc.hInstance = GetModuleHandleA(nullptr); wc.lpszClassName = "OpenMW_NativeOverlayULW"; RegisterClassA(&wc);
    g_ovWnd = CreateWindowExA(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName, "OpenMW Native Overlay", WS_POPUP, 24, 24, 396, 144, nullptr, nullptr, wc.hInstance, nullptr);
    uint64_t lastPaint = 0, lastCfgCheck = 0; bool wasShown = false;
    while (g_run.load()) {
        if (GetTickCount64() - lastCfgCheck >= 500) { lastCfgCheck = GetTickCount64(); char cfg[MAX_PATH]{}; GetCfgPath(cfg, MAX_PATH); uint64_t mt = GetCfgMtime(cfg); if (mt != 0 && mt != g_cfgMtime) LoadConfig(); }
        static bool a7=false,a8=false,a9=false,a10=false,a11=false,ab=false;
        bool d7=(GetAsyncKeyState(g_vkTog)&0x8000)!=0, d8=(GetAsyncKeyState(g_vkThm)&0x8000)!=0, d9=(GetAsyncKeyState(g_vkCor)&0x8000)!=0, d10=(GetAsyncKeyState(g_vkMin)&0x8000)!=0;
        if(d7&&!a7){ g_visible.store(!g_visible.load()); SaveConfig(); } a7=d7;
        if(d8&&!a8){ int n=(g_themeIdx.load()+1)%5; g_themeIdx.store(n); g_accent=kThemes[n]; SaveConfig(); } a8=d8;
        if(d9&&!a9){ g_cornerIdx.store((g_cornerIdx.load()+1)%4); SaveConfig(); } a9=d9;
        if(d10&&!a10){ g_mini.store(!g_mini.load()); SaveConfig(); } a10=d10;
        bool d11=(GetAsyncKeyState(g_vkRec)&0x8000)!=0; if(d11&&!a11){ g_recCsv.store(!g_recCsv.load()); } a11=d11;
        bool db=(g_vkBind>0)&&((GetAsyncKeyState(g_vkBind)&0x8000)!=0); if(db&&!ab){ DispatchBoundCmd(); } ab=db;
        HWND game = FindOpenMWWindow(); bool show = g_visible.load() && (game != nullptr);
        if (show) {
            bool mini = g_mini.load(); int W = mini ? 268 : 396, H = mini ? 28 : 126;
            RECT rc{}; GetClientRect(game, &rc); int cw = rc.right - rc.left, ch = rc.bottom - rc.top; int c = g_cornerIdx.load();
            int ox = (c == 1 || c == 2) ? (cw - W - g_ovPosX) : g_ovPosX;
            int oy = (c == 2 || c == 3) ? (ch - H - g_ovPosY) : g_ovPosY;
            POINT pt{ ox, oy }; ClientToScreen(game, &pt); SetWindowLongPtrA(g_ovWnd, GWLP_HWNDPARENT, (LONG_PTR)game);
            if (!wasShown) { ShowWindow(g_ovWnd, SW_SHOWNOACTIVATE); wasShown = true; }
            SetWindowPos(g_ovWnd, HWND_TOPMOST, pt.x, pt.y, W, H, SWP_NOACTIVATE);
            if (GetTickCount64() - lastPaint >= 33) { RenderLayered(g_ovWnd, pt.x, pt.y, W, H, mini); lastPaint = GetTickCount64(); }
        } else if (wasShown) { ShowWindow(g_ovWnd, SW_HIDE); wasShown = false; }
        MSG msg{}; while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); } Sleep(10);
    }
    if (g_ovWnd) { DestroyWindow(g_ovWnd); g_ovWnd = nullptr; } UnregisterClassA("OpenMW_NativeOverlayULW", wc.hInstance); return 0;
}
extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) { g_api = api; g_run.store(true); g_th = CreateThread(nullptr, 0, OverlayThread, nullptr, 0, nullptr); return true; }
extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() { g_run.store(false); if (g_th) { WaitForSingleObject(g_th, 1000); CloseHandle(g_th); g_th = nullptr; } }
