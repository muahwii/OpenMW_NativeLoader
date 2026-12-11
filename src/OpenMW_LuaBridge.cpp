#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <xinput.h>
#include <algorithm>
#include <cmath>
#include <psapi.h>
#include <mmsystem.h>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <string>
#include <algorithm>
#include <vector>
#include <thread>
#include <atomic>
#include <fstream>
#include <shlobj.h>
#include "openmw_native_api.h"

static const OpenMWPluginAPI* g_api = nullptr;
static std::atomic<bool> g_run{false};
static std::thread g_th;
static int g_reloads = 0;
static std::string g_mem, g_scan = "0x0", g_logPath, g_statePath, g_lastWritten; static HANDLE g_hMap = nullptr; static char* g_pMap = nullptr; static HANDLE g_hCmdMap = nullptr; static char* g_pCmdMap = nullptr; static uint32_t g_lastExtSeq = 0, g_luaExtSeq = 0; static std::string g_luaExtCmd, g_ovBanner, g_userDataDir, g_ioResult; static uint64_t g_ovBannerUntil = 0; static int g_ovToggle = 0, g_ovRec = 0, g_ovX = 18, g_ovY = 18, g_targetFps = 0; static uint32_t g_ovRecClear = 0; static double g_realFps = 0.0, g_frameMs = 0.0; static uint64_t g_frameCnt = 0; static HANDLE g_hFrameMap = nullptr; static const char* g_pFrameMap = nullptr; static HANDLE g_hPlugStateMap = nullptr; static const char* g_pPlugStateMap = nullptr; static HANDLE g_hPlugEvtMap = nullptr; static const char* g_pPlugEvtMap = nullptr; static HANDLE g_hPlugCmdOut = nullptr; static char* g_pPlugCmdOut = nullptr; static uint32_t g_plugCmdSeq = 0; static std::string g_ovColor = "40B4FF"; static uint32_t g_keyMask = 0, g_sndId = 0; static int g_winW = 0, g_winH = 0, g_focused = 0; static uint32_t g_ramMB = 0; static double g_peakMouseSpd = 0.0, g_lastMouseDx = 0.0, g_lastMouseDy = 0.0; static uint64_t g_qpcUs = 0;
static uint64_t g_rumbleUntil = 0;
static bool g_rumbleActive = false;

static uint64_t FileTimeU64(const std::string& path) {
    WIN32_FILE_ATTRIBUTE_DATA d{};
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &d)) return 0;
    return ((uint64_t)d.ftLastWriteTime.dwHighDateTime << 32) | d.ftLastWriteTime.dwLowDateTime;
}

static std::string DirName(const std::string& path) {
    size_t pos = path.find_last_of("\\/");
    return (pos == std::string::npos) ? "." : path.substr(0, pos);
}

static void DiscoverPaths() {
    char exeBuf[MAX_PATH] = {0}, docBuf[MAX_PATH] = {0}, usrBuf[MAX_PATH] = {0};
    GetModuleFileNameA(nullptr, exeBuf, MAX_PATH);
    std::string exeDir = DirName(exeBuf);
    SHGetFolderPathA(nullptr, CSIDL_PERSONAL, nullptr, 0, docBuf);
    GetEnvironmentVariableA("USERPROFILE", usrBuf, MAX_PATH);

    char locBuf[MAX_PATH] = {0};
    GetEnvironmentVariableA("LOCALAPPDATA", locBuf, MAX_PATH);
    std::vector<std::string> candidates = {
        exeDir + "\\openmw.log",
        std::string(docBuf) + "\\My Games\\OpenMW\\openmw.log",
        std::string(usrBuf) + "\\Documents\\My Games\\OpenMW\\openmw.log",
        std::string(usrBuf) + "\\OneDrive\\Documents\\My Games\\OpenMW\\openmw.log",
        std::string(locBuf) + "\\openmw\\openmw.log"
    };
    const char* cmdLine = GetCommandLineA();
    if (const char* cp = cmdLine ? strstr(cmdLine, "--config") : nullptr) {
        cp += 8;
        while (*cp == ' ' || *cp == '=') cp++;
        char q = (*cp == '"') ? *cp++ : ' ';
        std::string cdir;
        while (*cp && *cp != q && !(q == ' ' && *cp == ' ')) cdir += *cp++;
        if (!cdir.empty()) candidates.insert(candidates.begin(), cdir + "\\openmw.log");
    }

    std::string rootGuess = DirName(DirName(exeDir));
    WIN32_FIND_DATAA fd{};
    HANDLE hFind = FindFirstFileA((rootGuess + "\\profiles\\*").c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.') {
                candidates.push_back(rootGuess + "\\profiles\\" + fd.cFileName + "\\openmw.log");
            }
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }

    uint64_t bestTime = 0;
    for (const auto& c : candidates) {
        uint64_t t = FileTimeU64(c);
        if (t >= bestTime && t > 0) { bestTime = t; g_logPath = c; }
    }
    if (g_logPath.empty()) g_logPath = candidates[1];

    std::string cfgPath = DirName(g_logPath) + "\\openmw.cfg";
    std::ifstream cfg(cfgPath);
    std::string line;
    while (std::getline(cfg, line)) {
        if (line.rfind("data=", 0) == 0 && line.find("OpenMW_NativeBridge") != std::string::npos) {
            std::string dir = line.substr(5);
            if (!dir.empty() && dir.front() == '"') dir.erase(0, 1);
            if (!dir.empty() && (dir.back() == '"' || dir.back() == '\r')) {
                while (!dir.empty() && (dir.back() == '"' || dir.back() == '\r')) dir.pop_back();
            }
            for (char& ch : dir) if (ch == '/') ch = '\\';
            g_statePath = dir + "\\native_state.txt";
        }
    }
    if (g_statePath.empty()) {
        std::vector<std::string> modGuesses = {
            exeDir + "\\lua_mod\\OpenMW_NativeBridge\\native_state.txt",
            rootGuess + "\\mods\\OpenMW_NativeBridge\\native_state.txt"
        };
        for (const auto& mg : modGuesses) {
            if (GetFileAttributesA(DirName(mg).c_str()) != INVALID_FILE_ATTRIBUTES) { g_statePath = mg; break; }
        }
    }
    if (g_statePath.empty()) { g_statePath = exeDir + "\\OpenMW_NativeBridge_state.lua"; } g_userDataDir = exeDir + "\\OpenMW_UserData"; CreateDirectoryA(g_userDataDir.c_str(), nullptr);
}

static std::string Esc(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        if (c == '\\') o += "\\\\"; else if (c == '"') o += "\\\"";
        else if (c == '\n') o += "\\n"; else if (c >= 32) o += (char)c;
    }
    return o;
}

static std::string GetClip() {
    std::string s;
    if (OpenClipboard(nullptr)) {
        if (HANDLE h = GetClipboardData(CF_TEXT)) {
            if (char* p = (char*)GlobalLock(h)) { s = p; GlobalUnlock(h); }
        }
        CloseClipboard();
    }
    return s;
}

static void SetClip(const std::string& s) {
    if (!OpenClipboard(nullptr)) return;
    EmptyClipboard();
    if (HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, s.size() + 1)) {
        memcpy(GlobalLock(h), s.c_str(), s.size() + 1);
        GlobalUnlock(h);
        SetClipboardData(CF_TEXT, h);
    }
    CloseClipboard();
}

static void WriteState() {
    if (g_statePath.empty()) { return; }
    static HANDLE s_hWriterMutex = CreateMutexA(nullptr, TRUE, "Local\\OpenMW_LuaBridge_Writer");
    static bool s_isPrimary = (s_hWriterMutex && GetLastError() != ERROR_ALREADY_EXISTS);
    if (!s_isPrimary && g_winW == 0 && g_winH == 0 && g_ramMB < 64) { return; } if (!g_hCmdMap) { g_hCmdMap = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 1024, "Local\\OpenMW_NativeCmd"); if (g_hCmdMap) g_pCmdMap = (char*)MapViewOfFile(g_hCmdMap, FILE_MAP_ALL_ACCESS, 0, 0, 1024); } if (!g_hMap) { g_hMap = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 4096, "Local\\OpenMW_NativeBridge"); if (g_hMap) g_pMap = (char*)MapViewOfFile(g_hMap, FILE_MAP_ALL_ACCESS, 0, 0, 4096); }
    char b[4096];
    snprintf(b, sizeof(b), "loaded=1\napiVersion=7\nexeBase=0x%llX\nreloadCount=%d\nclipboard=%s\nlastMem=%s\nlastScan=%s\nextCmdSeq=%u\nextCmd=%s\novToggle=%d\novRec=%d\novRecClear=%u\novX=%d\novY=%d\novColor=%s\novBanner=%s\nkeyMask=%u\nwinW=%d\nwinH=%d\nfocused=%d\nramMB=%u\ntargetFps=%d\nrealFps=%.1f\nframeMs=%.2f\nframes=%llu\nioResult=%s\nqpcUs=%llu\nmouseDx=%.1f\nmouseDy=%.1f\nmousePeakSpd=%.1f\n", (unsigned long long)(g_api ? g_api->exeBase : 0), g_reloads, Esc(GetClip()).c_str(), Esc(g_mem).c_str(), Esc(g_scan).c_str(), g_luaExtSeq, Esc(g_luaExtCmd).c_str(), g_ovToggle, g_ovRec, g_ovRecClear, g_ovX, g_ovY, Esc(g_ovColor).c_str(), Esc(g_ovBanner).c_str(), g_keyMask, g_winW, g_winH, g_focused, g_ramMB, g_targetFps, g_realFps, g_frameMs, (unsigned long long)g_frameCnt, Esc(g_ioResult).c_str(), (unsigned long long)g_qpcUs, g_lastMouseDx, g_lastMouseDy, g_peakMouseSpd); g_peakMouseSpd *= 0.65;
    if (!g_pPlugStateMap) { if (!g_hPlugStateMap) g_hPlugStateMap = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\OpenMW_PluginState"); if (g_hPlugStateMap) g_pPlugStateMap = (const char*)MapViewOfFile(g_hPlugStateMap, FILE_MAP_READ, 0, 0, 4096); }
    if (!g_pPlugEvtMap) { if (!g_hPlugEvtMap) g_hPlugEvtMap = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\OpenMW_PluginEvent"); if (g_hPlugEvtMap) g_pPlugEvtMap = (const char*)MapViewOfFile(g_hPlugEvtMap, FILE_MAP_READ, 0, 0, 4096); }
    std::string evLine = "pluginEvents=";
    if (g_pPlugEvtMap && g_pPlugEvtMap[0]) { std::string rawE(g_pPlugEvtMap); for (char& ch : rawE) if (ch == '\n') ch = ';'; else if (ch == '\r') ch = ' '; evLine += rawE; }
    evLine += "\n";
    std::string cur(b); cur += evLine;
    if (g_pPlugStateMap && g_pPlugStateMap[0]) {
        std::string extra(g_pPlugStateMap);
        if (cur.size() + extra.size() < 4095) cur += extra;
    }
    if (g_pMap) { snprintf(g_pMap, 4096, "%s", cur.c_str()); } if (cur == g_lastWritten) return; g_lastWritten = cur; HANDLE h = CreateFileA(g_statePath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h != INVALID_HANDLE_VALUE) { DWORD w; std::string fOut = cur; WriteFile(h, fOut.c_str(), (DWORD)fOut.size(), &w, nullptr); CloseHandle(h); }
}

static std::string ReadMem(uintptr_t rva, size_t n) {
    if (!g_api || !g_api->exeBase || !n || n > 64 || rva + n > g_api->exeSize) return "ERR_OOB";
    const uint8_t* a = (const uint8_t*)(g_api->exeBase + rva);
    MEMORY_BASIC_INFORMATION m{};
    if (!VirtualQuery(a, &m, sizeof(m)) || m.State != MEM_COMMIT || (m.Protect & PAGE_NOACCESS)) return "ERR_PROT";
    std::string h; char t[4];
    for (size_t i = 0; i < n; ++i) { snprintf(t, 4, i ? " %02X" : "%02X", a[i]); h += t; }
    return h;
}


static void BackupNewestSave(const std::string& exeDir) {
    if (g_logPath.empty()) return;
    std::string savesRoot = DirName(g_logPath) + "\\saves";
    std::string bestFile, bestName;
    uint64_t bestTime = 0;
    WIN32_FIND_DATAA fdDir{};
    HANDLE hDir = FindFirstFileA((savesRoot + "\\*").c_str(), &fdDir);
    if (hDir != INVALID_HANDLE_VALUE) {
        do {
            if ((fdDir.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fdDir.cFileName[0] != '.') {
                std::string sub = savesRoot + "\\" + fdDir.cFileName;
                WIN32_FIND_DATAA fdSav{};
                HANDLE hSav = FindFirstFileA((sub + "\\*.omwsave").c_str(), &fdSav);
                if (hSav != INVALID_HANDLE_VALUE) {
                    do {
                        if (!(fdSav.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                            std::string full = sub + "\\" + fdSav.cFileName;
                            uint64_t t = FileTimeU64(full);
                            if (t >= bestTime && t > 0) { bestTime = t; bestFile = full; bestName = fdSav.cFileName; }
                        }
                    } while (FindNextFileA(hSav, &fdSav));
                    FindClose(hSav);
                }
            }
        } while (FindNextFileA(hDir, &fdDir));
        FindClose(hDir);
    }
    if (bestFile.empty()) return;
    std::string bkDir = exeDir + "\\OpenMW_Plugins\\save_backups";
    CreateDirectoryA(bkDir.c_str(), nullptr);
    SYSTEMTIME st{}; GetLocalTime(&st);
    char dst[MAX_PATH]{};
    snprintf(dst, sizeof(dst), "%s\\%04d%02d%02d_%02d%02d%02d_%s", bkDir.c_str(), st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, bestName.c_str());
    if (CopyFileA(bestFile.c_str(), dst, FALSE) && g_api && g_api->SetSharedState) {
        g_api->SetSharedState("lastSaveBackup", bestName.c_str());
    }
    std::vector<std::pair<uint64_t, std::string>> allBk;
    WIN32_FIND_DATAA fdBk{};
    HANDLE hBk = FindFirstFileA((bkDir + "\\*.omwsave").c_str(), &fdBk);
    if (hBk != INVALID_HANDLE_VALUE) {
        do {
            if (!(fdBk.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                std::string full = bkDir + "\\" + fdBk.cFileName;
                allBk.emplace_back(FileTimeU64(full), full);
            }
        } while (FindNextFileA(hBk, &fdBk));
        FindClose(hBk);
    }
    std::sort(allBk.begin(), allBk.end());
    while (allBk.size() > 3) { DeleteFileA(allBk.front().second.c_str()); allBk.erase(allBk.begin()); }
}

static void Exec(const std::string& c) {
    if (c.rfind("RUMBLE|", 0) == 0) {
        float left = 0.0f, right = 0.0f;
        int ms = 100;
        if (sscanf(c.c_str() + 7, "%f|%f|%d", &left, &right, &ms) == 3 &&
            std::isfinite(left) && std::isfinite(right)) {
            left = std::clamp(left, 0.0f, 1.0f);
            right = std::clamp(right, 0.0f, 1.0f);
            ms = std::clamp(ms, 0, 5000);

            XINPUT_VIBRATION vibration{};
            vibration.wLeftMotorSpeed = static_cast<WORD>(left * 65535.0f);
            vibration.wRightMotorSpeed = static_cast<WORD>(right * 65535.0f);

            if (XInputSetState(0, &vibration) == ERROR_SUCCESS) {
                g_rumbleActive = (ms > 0);
                g_rumbleUntil = g_rumbleActive
                    ? GetTickCount64() + static_cast<uint64_t>(ms)
                    : 0;
            }
        }
    }
    else if (c.rfind("CLIP|", 0) == 0) { SetClip(c.substr(5)); WriteState(); }
    else if (c == "SYNC") { DiscoverPaths(); WriteState(); }
    else if (c == "BACKUP_SAVE") { char exe[MAX_PATH]{}; GetModuleFileNameA(nullptr, exe, MAX_PATH); BackupNewestSave(DirName(exe)); }
    else if (c.rfind("EVAL_RES|", 0) == 0 && g_api && g_api->SetSharedState) {
        g_api->SetSharedState("lastLuaEval", c.substr(9).c_str());
    }
    else if (c.rfind("PROF|", 0) == 0 && g_api && g_api->SetSharedState) {
        size_t bar = c.find('|', 5);
        if (bar != std::string::npos) {
            std::string tag = c.substr(5, bar - 5);
            long us = atol(c.c_str() + bar + 1);
            char ubuf[32]{}; snprintf(ubuf, sizeof(ubuf), "%ld", us);
            g_api->SetSharedState("hotspotTop", tag.c_str());
            g_api->SetSharedState("hotspotUs", ubuf);
            if (us >= 2500) {
                char msg[96]{}; snprintf(msg, sizeof(msg), "[HOTSPOT] %s: %.2f ms", tag.c_str(), us / 1000.0);
                g_ovBanner = msg; g_ovBannerUntil = GetTickCount64() + 2500; WriteState();
            }
        }
    }
    else if (c == "RELOAD") { g_reloads++; DiscoverPaths(); WriteState(); }
    else if (c.rfind("LUA|", 0) == 0) { g_luaExtSeq++; g_luaExtCmd = c.substr(4); WriteState(); } else if (c.rfind("OV_CFG|", 0) == 0) {
        int x = 18, y = 18; char hex[16] = "40B4FF";
        if (sscanf(c.c_str() + 7, "%d|%d|%15s", &x, &y, hex) >= 2) {
            g_ovX = x; g_ovY = y; g_ovColor = hex; WriteState();
        }
    } else if (c.rfind("FPS_CAP|", 0) == 0) { g_targetFps = atoi(c.c_str() + 8); WriteState(); } else if (c == "OV_TOGGLE") { g_ovToggle++; WriteState(); } else if (c.rfind("OV_BANNER|", 0) == 0) { int ms = 1500; const char* p2 = strchr(c.c_str() + 10, '|'); if (p2) { ms = atoi(c.c_str() + 10); g_ovBanner = std::string(p2 + 1); g_ovBannerUntil = GetTickCount64() + (uint64_t)(ms > 0 ? ms : 1500); WriteState(); } } else if (c.rfind("SND|", 0) == 0) {
        int vol = 1000; const char* p2 = strchr(c.c_str() + 4, '|');
        if (p2) {
            vol = atoi(c.c_str() + 4); if (vol < 0) vol = 0; if (vol > 1000) vol = 1000;
            std::string path = p2 + 1;
            uint32_t id = ++g_sndId;
            std::thread([path, vol, id]() {
                char alias[32], cmdOpen[600], cmdVol[128], cmdPlay[128], cmdClose[128];
                snprintf(alias, sizeof(alias), "omw_snd_%u", id);
                snprintf(cmdOpen, sizeof(cmdOpen), "open \"%s\" alias %s", path.c_str(), alias);
                snprintf(cmdVol, sizeof(cmdVol), "setaudio %s volume to %d", alias, vol);
                snprintf(cmdPlay, sizeof(cmdPlay), "play %s wait", alias);
                snprintf(cmdClose, sizeof(cmdClose), "close %s", alias);
                if (mciSendStringA(cmdOpen, nullptr, 0, nullptr) == 0) {
                    mciSendStringA(cmdVol, nullptr, 0, nullptr);
                    mciSendStringA(cmdPlay, nullptr, 0, nullptr);
                    mciSendStringA(cmdClose, nullptr, 0, nullptr);
                }
            }).detach();
        }
    } else if (c.rfind("LIST|", 0) == 0) {
        std::string sub = c.substr(5);
        if (sub.find("..") == std::string::npos) {
            std::string dir = g_userDataDir + (sub.empty() ? "" : ("\\" + sub));
            WIN32_FIND_DATAA fd{}; std::string list;
            HANDLE hf = FindFirstFileA((dir + "\\*").c_str(), &fd);
            if (hf != INVALID_HANDLE_VALUE) {
                do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { if (!list.empty()) list += ";"; list += fd.cFileName; } } while (FindNextFileA(hf, &fd));
                FindClose(hf);
            }
            g_ioResult = list; WriteState();
        }
    } else if (c.rfind("FREAD|", 0) == 0) {
        std::string sub = c.substr(6);
        if (sub.find("..") == std::string::npos && !sub.empty()) {
            std::ifstream ifs(g_userDataDir + "\\" + sub, std::ios::binary);
            std::string data((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
            if (data.size() > 2048) data.resize(2048);
            g_ioResult = data; WriteState();
        }
    } else if (c.rfind("PLGCMD|", 0) == 0) {
        size_t bar = c.find('|', 7);
        if (bar != std::string::npos) {
            std::string ch = c.substr(7, bar - 7), pay = c.substr(bar + 1);
            if (!g_pPlugCmdOut) {
                if (!g_hPlugCmdOut) g_hPlugCmdOut = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 4096, "Local\\OpenMW_PluginCmd");
                if (g_hPlugCmdOut) g_pPlugCmdOut = (char*)MapViewOfFile(g_hPlugCmdOut, FILE_MAP_ALL_ACCESS, 0, 0, 4096);
            }
            if (g_pPlugCmdOut && !ch.empty()) {
                snprintf(g_pPlugCmdOut, 4096, "%u|%s|%s", ++g_plugCmdSeq, ch.c_str(), pay.c_str());
            }
        }
    } else if (c.rfind("PLGCFG_SET|", 0) == 0 && g_api && g_api->SetPluginConfig) {
        size_t b1 = c.find('|', 11);
        size_t b2 = (b1 != std::string::npos) ? c.find('|', b1 + 1) : std::string::npos;
        if (b1 != std::string::npos && b2 != std::string::npos) {
            std::string plg = c.substr(11, b1 - 11), key = c.substr(b1 + 1, b2 - b1 - 1), val = c.substr(b2 + 1);
            if (g_api->SetPluginConfig(plg.c_str(), key.c_str(), val.c_str()) && g_api->SetSharedState) {
                g_api->SetSharedState(("cfg_" + plg + "_" + key).c_str(), val.c_str());
            }
        }
    } else if (c.rfind("PLGCFG_GET|", 0) == 0 && g_api && g_api->GetPluginConfig) {
        size_t b1 = c.find('|', 11);
        size_t b2 = (b1 != std::string::npos) ? c.find('|', b1 + 1) : std::string::npos;
        if (b1 != std::string::npos && b2 != std::string::npos) {
            std::string plg = c.substr(11, b1 - 11), key = c.substr(b1 + 1, b2 - b1 - 1), defv = c.substr(b2 + 1);
            char out[512]{};
            g_api->GetPluginConfig(plg.c_str(), key.c_str(), defv.c_str(), out, sizeof(out));
            if (g_api->SetSharedState) g_api->SetSharedState(("cfg_" + plg + "_" + key).c_str(), out);
        }
    } else if (c.rfind("OV_BIND|", 0) == 0 && g_api && g_api->SetPluginConfig) {
        size_t b1 = c.find('|', 8);
        size_t b2 = (b1 != std::string::npos) ? c.find('|', b1 + 1) : std::string::npos;
        if (b1 != std::string::npos && b2 != std::string::npos) {
            std::string hexVk = c.substr(8, b1 - 8), ch = c.substr(b1 + 1, b2 - b1 - 1), pay = c.substr(b2 + 1);
            g_api->SetPluginConfig("overlay_config", "bindKey", hexVk.c_str());
            g_api->SetPluginConfig("overlay_config", "bindCmd", (ch + "|" + pay).c_str());
        }
    } else if (c.rfind("FWRITE|", 0) == 0) {
        size_t bar = c.find('|', 7);
        if (bar != std::string::npos) {
            std::string sub = c.substr(7, bar - 7);
            if (sub.find("..") == std::string::npos && !sub.empty()) {
                std::ofstream ofs(g_userDataDir + "\\" + sub, std::ios::binary | std::ios::trunc);
                ofs << c.substr(bar + 1);
            }
        }
    } else if (c == "TEL_START") { g_ovRec = 1; WriteState(); }
    else if (c == "TEL_STOP") { g_ovRec = 0; WriteState(); }
    else if (c == "TEL_CLEAR") { ++g_ovRecClear; WriteState(); if (HWND w = GetForegroundWindow()) FlashWindow(w, TRUE); }
    else if (c == "FLASH") { if (HWND w = GetForegroundWindow()) FlashWindow(w, TRUE); }
    else if (c.rfind("BEEP|", 0) == 0) { PlaySoundA("SystemAsterisk", NULL, SND_ALIAS | SND_ASYNC); }
    else if (c.rfind("READMEM|", 0) == 0) {
        unsigned long long r = 0; size_t n = 4;
        if (sscanf(c.c_str() + 8, "%llx|%zu", &r, &n) >= 1) { g_mem = ReadMem((uintptr_t)r, n); WriteState(); }
    } else if (c.rfind("SCAN|", 0) == 0 && g_api && g_api->FindPattern) {
        char hx[32]; snprintf(hx, 32, "0x%llX", (unsigned long long)g_api->FindPattern(c.substr(5).c_str()));
        g_scan = hx; WriteState();
    }
}

static void Loop() {
    LARGE_INTEGER off{}, qFreq{}, qPrev{}, qNow{}; QueryPerformanceFrequency(&qFreq); QueryPerformanceCounter(&qPrev); POINT ptPrev{}; GetCursorPos(&ptPrev); bool init = false; uint64_t tSync = 0;
    while (g_run.load()) {
        QueryPerformanceCounter(&qNow); g_qpcUs = (uint64_t)((qNow.QuadPart * 1000000ULL) / (qFreq.QuadPart ? qFreq.QuadPart : 1)); double dtS = (double)(qNow.QuadPart - qPrev.QuadPart) / (double)(qFreq.QuadPart ? qFreq.QuadPart : 1); POINT ptCur{}; if (GetCursorPos(&ptCur) && dtS > 0.0005) { double dx = (double)(ptCur.x - ptPrev.x), dy = (double)(ptCur.y - ptPrev.y); double spd = sqrt(dx*dx + dy*dy) / dtS; g_lastMouseDx = dx; g_lastMouseDy = dy; if (spd > g_peakMouseSpd) g_peakMouseSpd = spd; ptPrev = ptCur; qPrev = qNow; } if (g_pCmdMap && g_pCmdMap[0]) { uint32_t seq = 0; const char* col = strchr(g_pCmdMap, ':'); if (col && sscanf(g_pCmdMap, "%u:", &seq) == 1 && seq != g_lastExtSeq) { g_lastExtSeq = seq; Exec(std::string(col + 1)); } } if (!g_ovBanner.empty() && GetTickCount64() >= g_ovBannerUntil) { g_ovBanner.clear(); WriteState(); } uint32_t km = 0;
        const int vks[22] = { VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2, VK_SHIFT, VK_CONTROL, VK_MENU, VK_SPACE, VK_TAB, VK_ESCAPE, VK_RETURN, VK_F1, VK_F2, VK_F3, VK_F4, VK_F5, VK_F6, VK_F7, VK_F8, VK_F10, VK_F12 };
        for (int i = 0; i < 22; ++i) if (GetAsyncKeyState(vks[i]) & 0x8000) km |= (1u << i);
        g_keyMask = km;
        HWND fg = GetForegroundWindow(); DWORD fpid = 0; if (fg) GetWindowThreadProcessId(fg, &fpid);
        g_focused = (fpid == GetCurrentProcessId()) ? 1 : 0;
        if (g_focused && fg) { RECT rc{}; if (GetClientRect(fg, &rc)) { g_winW = rc.right - rc.left; g_winH = rc.bottom - rc.top; } }
        PROCESS_MEMORY_COUNTERS pmc{}; if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) g_ramMB = (uint32_t)(pmc.WorkingSetSize / (1024 * 1024));
        if (!g_pFrameMap) { if (!g_hFrameMap) g_hFrameMap = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\OpenMW_EngineFrame"); if (g_hFrameMap) g_pFrameMap = (const char*)MapViewOfFile(g_hFrameMap, FILE_MAP_READ, 0, 0, 512); } if (g_pFrameMap) { if (const char* s = strstr(g_pFrameMap, "realFps=")) g_realFps = atof(s + 8); if (const char* s = strstr(g_pFrameMap, "frameMs=")) g_frameMs = atof(s + 8); if (const char* s = strstr(g_pFrameMap, "frames=")) g_frameCnt = _strtoui64(s + 7, nullptr, 10); } if (GetTickCount64() - tSync >= 100) { DiscoverPaths(); WriteState(); tSync = GetTickCount64(); }
        HANDLE h = CreateFileA(g_logPath.c_str(), GENERIC_READ, 7, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            LARGE_INTEGER sz{};
            if (GetFileSizeEx(h, &sz)) {
                if (!init || sz.QuadPart < off.QuadPart) { off = sz; init = true; }
                else if (sz.QuadPart > off.QuadPart) {
                    DWORD n = (DWORD)std::min<LONGLONG>(sz.QuadPart - off.QuadPart, 65536);
                    off.QuadPart = sz.QuadPart - n;
                    SetFilePointerEx(h, off, nullptr, FILE_BEGIN);
                    std::string buf(n, '\0'); DWORD rd = 0;
                    if (ReadFile(h, &buf[0], n, &rd, nullptr) && rd) {
                        off.QuadPart += rd;
                        for (size_t p = 0; (p = buf.find("__OMWSE__:", p)) != std::string::npos;) {
                            size_t s = p + 10, e = buf.find_first_of("\r\n", s);
                            Exec(e == std::string::npos ? buf.substr(s) : buf.substr(s, e - s));
                            p = (e == std::string::npos) ? buf.size() : e;
                        }
                    }
                }
            }
            CloseHandle(h);
        }
        if (g_rumbleActive && GetTickCount64() >= g_rumbleUntil) {
            XINPUT_VIBRATION stop{};
            XInputSetState(0, &stop);
            g_rumbleActive = false;
            g_rumbleUntil = 0;
        }
        Sleep(5);
    }
}

extern "C" __declspec(dllexport) bool OpenMWPlugin_Init(const OpenMWPluginAPI* api) {
    g_api = api; DiscoverPaths(); WriteState();
    if (g_api && g_api->Log) g_api->Log("[OpenMW_LuaBridge] Portable API v2 ready (Log=%s).", g_logPath.c_str());
    g_run.store(true); g_th = std::thread(Loop); return true;
}
extern "C" __declspec(dllexport) void OpenMWPlugin_Shutdown() { g_run.store(false); if (g_th.joinable()) g_th.join();
    if (g_rumbleActive) {
        XINPUT_VIBRATION stop{};
        XInputSetState(0, &stop);
        g_rumbleActive = false;
    }
    if (g_pMap) { UnmapViewOfFile(g_pMap); g_pMap = nullptr; } if (g_hMap) { CloseHandle(g_hMap); g_hMap = nullptr; } if (g_pCmdMap) { UnmapViewOfFile(g_pCmdMap); g_pCmdMap = nullptr; } if (g_hCmdMap) { CloseHandle(g_hCmdMap); g_hCmdMap = nullptr; } }

