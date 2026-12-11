#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <conio.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>

static bool IsOpenMWRunning() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32 pe{}; pe.dwSize = sizeof(pe);
    bool found = false;
    if (Process32First(snap, &pe)) {
        do {
            if (_stricmp(pe.szExeFile, "openmw.exe") == 0) { found = true; break; }
        } while (Process32Next(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

static void SendExtCmd(uint32_t& seq, const char* cmd) {
    HANDLE hc = OpenFileMappingA(FILE_MAP_WRITE, FALSE, "Local\\OpenMW_NativeCmd");
    if (!hc) return;
    if (char* pc = static_cast<char*>(MapViewOfFile(hc, FILE_MAP_WRITE, 0, 0, 1024))) {
        snprintf(pc, 1024, "%u:%s", ++seq, cmd);
        UnmapViewOfFile(pc);
    }
    CloseHandle(hc);
}

static void CloseShm(HANDLE& hMap, const char*& pView) {
    if (pView) { UnmapViewOfFile(pView); pView = nullptr; }
    if (hMap) { CloseHandle(hMap); hMap = nullptr; }
}

static void ReadShm(HANDLE& hMap, const char*& pView, const char* name, size_t sz, char* out, size_t outSz) {
    if (!hMap) {
        hMap = OpenFileMappingA(FILE_MAP_READ, FALSE, name);
        if (hMap) pView = static_cast<const char*>(MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, sz));
    }
    if (pView) { memcpy(out, pView, outSz - 1); out[outSz - 1] = 0; }
    else { out[0] = 0; }
}
static std::string GetKvVal(const std::vector<std::pair<std::string, std::string>>& rows, const char* key, const char* defVal = "n/a") {
    for (const auto& kv : rows) {
        if (kv.first == key) return kv.second;
    }
    return defVal;
}
static std::vector<std::pair<std::string, std::string>> ParseKV(const char* raw, const std::string& filter) {
    std::vector<std::pair<std::string, std::string>> rows;
    if (!raw || !raw[0]) return rows;
    std::string text(raw);
    size_t pos = 0;
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos);
        std::string line = (nl == std::string::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t eq = line.find('=');
        if (eq != std::string::npos && eq > 0) {
            std::string k = line.substr(0, eq), v = line.substr(eq + 1);
            if (filter.empty() || k.find(filter) != std::string::npos || v.find(filter) != std::string::npos)
                rows.emplace_back(k, v);
        }
        if (nl == std::string::npos) break;
        pos = nl + 1;
    }
    return rows;
}

static std::string ListLoadedPlugins() {
    WIN32_FIND_DATAA fd{};
    HANDLE hFind = FindFirstFileA("OpenMW_Plugins\\*.dll", &fd);
    if (hFind == INVALID_HANDLE_VALUE) return "  (OpenMW_Plugins\\*.dll not found in current folder)\n";
    std::string out;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            char line[256]{};
            snprintf(line, sizeof(line), "  - %-28s (%llu KB)\n",
                fd.cFileName, static_cast<unsigned long long>((fd.nFileSizeLow + 1023ULL) / 1024ULL));
            out += line;
        }
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);
    return out.empty() ? "  (none)\n" : out;
}

static std::string ReadLogTail(const std::string& filter) {
    FILE* lf = fopen("OpenMW_NativeLoader.log", "rb");
    if (!lf) return "(no OpenMW_NativeLoader.log)\n";
    fseek(lf, 0, SEEK_END);
    long sz = ftell(lf);
    long start = sz > 4096 ? sz - 4096 : 0;
    fseek(lf, start, SEEK_SET);
    std::string buf((size_t)(sz - start), '\0');
    size_t n = fread(buf.data(), 1, buf.size(), lf);
    fclose(lf);
    buf.resize(n);
    std::vector<std::string> lines;
    size_t pos = 0;
    while (pos < buf.size()) {
        size_t nl = buf.find('\n', pos);
        std::string line = (nl == std::string::npos) ? buf.substr(pos) : buf.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty() && (filter.empty() || line.find(filter) != std::string::npos)) lines.push_back(line);
        if (nl == std::string::npos) break;
        pos = nl + 1;
    }
    std::string out;
    size_t begin = lines.size() > 25 ? lines.size() - 25 : 0;
    for (size_t i = begin; i < lines.size(); ++i) out += lines[i] + "\n";
    return out.empty() ? "(no matching log entries)\n" : out;
}
static std::string ListPluginConfigs(const std::string& filter) {
    WIN32_FIND_DATAA fd{};
    HANDLE hFind = FindFirstFileA("OpenMW_Plugins\\*.ini", &fd);
    if (hFind == INVALID_HANDLE_VALUE) return "  (no .ini files in OpenMW_Plugins\\)\n";
    std::string out;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::string fn(fd.cFileName);
        if (!filter.empty() && fn.find(filter) == std::string::npos) continue;
        out += "  [" + fn + "]\n";
        FILE* f = fopen(("OpenMW_Plugins\\" + fn).c_str(), "rb");
        if (f) {
            char line[512]{}; int shown = 0;
            while (fgets(line, sizeof(line), f) && shown < 12) {
                size_t len = strlen(line);
                while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n')) line[--len] = 0;
                if (len > 0) { out += std::string("    ") + line + "\n"; ++shown; }
            }
            fclose(f);
        }
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);
    return out.empty() ? "  (no matching .ini files)\n" : out;
}
static void WritePluginIniKey(const std::string& plugin, const std::string& key, const std::string& val) {
    CreateDirectoryA("OpenMW_Plugins", nullptr);
    std::string path = "OpenMW_Plugins\\" + plugin + ".ini";
    std::vector<std::string> lines;
    std::string prefix = key + "=", entry = prefix + val;
    bool replaced = false;
    if (FILE* f = fopen(path.c_str(), "rb")) {
        char line[512]{};
        while (fgets(line, sizeof(line), f)) {
            size_t len = strlen(line);
            while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n')) line[--len] = 0;
            if (strncmp(line, prefix.c_str(), prefix.size()) == 0) {
                if (!replaced) { lines.push_back(entry); replaced = true; }
            } else if (len > 0) lines.emplace_back(line);
        }
        fclose(f);
    }
    if (!replaced) lines.push_back(entry);
    if (FILE* out = fopen(path.c_str(), "wb")) {
        for (const auto& l : lines) fprintf(out, "%s\r\n", l.c_str());
        fclose(out);
    }
}
static void WriteDiagnosticSnapshot(bool alive, const char* b, const char* s, const char* c, const char* e, const std::vector<std::string>& hist) {
    FILE* f = fopen("OpenMW_Monitor_Snapshot.txt", "wb");
    if (!f) return;
    SYSTEMTIME st{}; GetLocalTime(&st);
    fprintf(f, "=== OpenMW_NativeLoader Diagnostic Snapshot (%04u-%02u-%02u %02u:%02u:%02u) ===\r\nStatus: %s\r\n\r\n[Bridge Telemetry]\r\n%s\r\n\r\n[Plugin State]\r\n%s\r\n\r\n[Last Plugin Cmd]\r\n%s\r\n\r\n[Event Ring]\r\n%s\r\n\r\n[Loaded Plugins]\r\n%s\r\n[Loader Log Tail]\r\n%s",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
        alive ? "CONNECTED" : "WAITING",
        (b && b[0]) ? b : "(none)",
        (s && s[0]) ? s : "(none)",
        (c && c[0]) ? c : "(none)",
        (e && e[0]) ? e : "(none)",
        ListLoadedPlugins().c_str(),
        ReadLogTail("").c_str());
    if (!hist.empty()) {
        fprintf(f, "\r\n[Recent Cmd History]\r\n");
        for (const auto& h : hist) fprintf(f, "  %s\r\n", h.c_str());
    }
    fclose(f);
}
static std::string PromptInput(HANDLE hOut, const char* prompt) {
    CONSOLE_CURSOR_INFO vis{ 20, TRUE }; SetConsoleCursorInfo(hOut, &vis);
    printf("\n%s", prompt); fflush(stdout);
    char buf[256]{};
    if (fgets(buf, sizeof(buf), stdin)) {
        size_t len = strlen(buf);
        while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r')) buf[--len] = 0;
    }
    CONSOLE_CURSOR_INFO hid{ 1, FALSE }; SetConsoleCursorInfo(hOut, &hid);
    return std::string(buf);
}
int main() {
    SetConsoleTitleA("OpenMW_NativeLoader v2.24.1 - Live Inspector & Monitor");
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO ci{ 1, FALSE }; SetConsoleCursorInfo(hOut, &ci);
    system("cls");
    HANDLE hBridge = nullptr, hState = nullptr, hCmd = nullptr, hEvt = nullptr;
    const char *pBridge = nullptr, *pState = nullptr, *pCmd = nullptr, *pEvt = nullptr;
    char curB[4096]{}, curS[4096]{}, curC[1024]{}, lastC[1024]{}, curE[4096]{}, prevFrame[16384]{};
    uint32_t seq = 100, cmdCount = 0;
    int viewMode = 1;
    bool wasAlive = false;
    std::string kvFilter;
    std::vector<std::string> cmdHistory;

    while (true) {
        bool alive = IsOpenMWRunning();
        if (!alive && (wasAlive || hBridge || hState || hCmd)) {
            CloseShm(hBridge, pBridge); CloseShm(hState, pState); CloseShm(hCmd, pCmd); CloseShm(hEvt, pEvt);
            lastC[0] = 0; cmdCount = 0; cmdHistory.clear();
        }
        wasAlive = alive;
        if (alive) {
            ReadShm(hBridge, pBridge, "Local\\OpenMW_NativeBridge", 4096, curB, sizeof(curB));
            ReadShm(hState, pState, "Local\\OpenMW_PluginState", 4096, curS, sizeof(curS));
            ReadShm(hCmd, pCmd, "Local\\OpenMW_PluginCmd", 1024, curC, sizeof(curC)); ReadShm(hEvt, pEvt, "Local\\OpenMW_PluginEvent", 4096, curE, sizeof(curE));
        } else { curB[0] = 0; curS[0] = 0; curC[0] = 0; curE[0] = 0; }

        if (curC[0] && strcmp(curC, lastC) != 0) {
            if (lastC[0] != 0) cmdCount++;
            strcpy(lastC, curC);
            SYSTEMTIME st{}; GetLocalTime(&st);
            char entry[1100]{};
            snprintf(entry, sizeof(entry), "[%02u:%02u:%02u] %s", st.wHour, st.wMinute, st.wSecond, curC);
            cmdHistory.emplace_back(entry);
            if (cmdHistory.size() > 8) cmdHistory.erase(cmdHistory.begin());
        }

        if (_kbhit()) {
            int ch = _getch();
            if (ch >= '1' && ch <= '4') { viewMode = ch - '0'; system("cls"); prevFrame[0] = 0; }
            else if (ch == 'b' || ch == 'B') SendExtCmd(seq, "BEEP|800|80");
            else if (ch == 'r' || ch == 'R') SendExtCmd(seq, "RELOAD_DLLS");
            else if (ch == 'f' || ch == 'F') SendExtCmd(seq, "FLASH");
            else if (ch == 'o' || ch == 'O') SendExtCmd(seq, "OVERLAY_TOGGLE");
            else if (ch == 'e' || ch == 'E') SendExtCmd(seq, "PLGCMD|custom_ping|monitor_test");
            else if (ch == 'd' || ch == 'D') { WriteDiagnosticSnapshot(alive, curB, curS, curC, curE, cmdHistory); Beep(980, 60); }
            else if (ch == 'k' || ch == 'K') { if (FILE* lf = fopen("OpenMW_NativeLoader.log", "wb")) fclose(lf); system("cls"); prevFrame[0] = 0; }
            else if (ch == 's' || ch == 'S') { kvFilter = PromptInput(hOut, "Filter PluginState KV (blank = all): "); system("cls"); prevFrame[0] = 0; }
            else if (ch == 'x' || ch == 'X') { kvFilter.clear(); system("cls"); prevFrame[0] = 0; }
            else if (ch == 'p' || ch == 'P') {
                std::string chan = PromptInput(hOut, "PLGCMD Channel: ");
                if (!chan.empty()) { std::string pay = PromptInput(hOut, "PLGCMD Payload: "); SendExtCmd(seq, ("PLGCMD|" + chan + "|" + pay).c_str()); }
                system("cls"); prevFrame[0] = 0;
            }
            else if (ch == 'i' || ch == 'I') {
                std::string plg = PromptInput(hOut, "Plugin INI Name (e.g. CustomPluginTemplate): ");
                if (!plg.empty()) {
                    std::string k = PromptInput(hOut, "Config Key: ");
                    if (!k.empty()) {
                        std::string v = PromptInput(hOut, "Config Value: ");
                        WritePluginIniKey(plg, k, v);
                        SendExtCmd(seq, ("PLGCFG_SET|" + plg + "|" + k + "|" + v).c_str());
                    }
                }
                system("cls"); prevFrame[0] = 0;
            }
            else if (ch == 't' || ch == 'T') {
                std::string fpsStr = PromptInput(hOut, "Set Target FPS Cap (0 = uncapped, e.g. 60): ");
                if (!fpsStr.empty()) {
                    SendExtCmd(seq, ("PLGCMD|SetTargetFps|" + fpsStr).c_str());
                }
                system("cls"); prevFrame[0] = 0;
            }
            else if (ch == 'c' || ch == 'C') { system("cls"); prevFrame[0] = 0; }
            else if (ch == 'q' || ch == 'Q') break;
        }

        auto allKvRows = ParseKV(curS, "");
        auto kvRows = (viewMode == 2 && !kvFilter.empty()) ? ParseKV(curS, kvFilter) : allKvRows;
        std::string body;
        if (viewMode == 1) {
            char hookStrip[256]{};
            snprintf(hookStrip, sizeof(hookStrip),
                "[EngineHooks C-VM Telemetry] FPS: %s | Frame: %s ms | Lua pcalls: %s | States: %s | GC: %s KB\n------------------------------------------------------------\n",
                GetKvVal(allKvRows, "hook.fps", "--").c_str(),
                GetKvVal(allKvRows, "hook.frametime_ms", "--").c_str(),
                GetKvVal(allKvRows, "hook.lua_pcalls", "0").c_str(),
                GetKvVal(allKvRows, "hook.lua_states", "0").c_str(), GetKvVal(allKvRows, "hook.lua_mem_kb", "0").c_str());
            body += hookStrip;
            body += "[Bridge Telemetry]\n"; body += curB[0] ? curB : "(waiting for Local\\OpenMW_NativeBridge...)\n";
            char kvHdr[128]{}; snprintf(kvHdr, sizeof(kvHdr), "\n------------------------------------------------------------\n[Plugin State] (%zu active keys | %zu / 4096 B)\n", kvRows.size(), strlen(curS));
            body += kvHdr; body += curS[0] ? curS : "(none)\n";
            char cmdHdr[1200]{}; snprintf(cmdHdr, sizeof(cmdHdr), "------------------------------------------------------------\n[Plugin Cmd Bus: %u] Last: %s\n", cmdCount, curC[0] ? curC : "(none)");
            body += cmdHdr;
        } else if (viewMode == 2) {
            char hdr[192]{}; snprintf(hdr, sizeof(hdr), "[PluginState KV Inspector] Keys: %zu | Used: %zu / 4096 B | Filter: %s\n\n", kvRows.size(), strlen(curS), kvFilter.empty() ? "(none)" : kvFilter.c_str());
            body += hdr;
            if (kvRows.empty()) body += "  (no matching key=value entries in Local\\OpenMW_PluginState)\n";
            else {
                body += "  KEY                              VALUE\n  -------------------------------- ----------------------------------------\n";
                for (const auto& kv : kvRows) { char row[512]{}; snprintf(row, sizeof(row), "  %-32s %s\n", kv.first.c_str(), kv.second.c_str()); body += row; }
            }
        } else if (viewMode == 3) {
            body += "[Loaded Native Plugins (OpenMW_Plugins\\)]\n" + ListLoadedPlugins();
            char busHdr[128]{}; snprintf(busHdr, sizeof(busHdr), "\n------------------------------------------------------------\n[Local\\OpenMW_PluginCmd History] (Total: %u)\n", cmdCount);
            body += busHdr;
            if (cmdHistory.empty()) body += "  (no commands observed yet - press [P] to dispatch PLGCMD)\n";
            else for (const auto& h : cmdHistory) body += "  " + h + "\n";
        } else if (viewMode == 4) {
            char evHdr[192]{}; snprintf(evHdr, sizeof(evHdr), "[SDK v5 Event Ring (Local\\OpenMW_PluginEvent)] Filter: %s\n\n", kvFilter.empty() ? "(none)" : kvFilter.c_str());
            body += evHdr;
            if (!curE[0]) {
                body += "  (no SDK v5 EmitLuaEvent entries in Local\\OpenMW_PluginEvent)\n";
            } else {
                body += "  SEQ    CHANNEL                  PAYLOAD\n  ------ ------------------------ ------------------------------------\n";
                std::string es(curE); size_t p = 0;
                while (p < es.size()) {
                    size_t nl = es.find('\n', p);
                    std::string ln = (nl == std::string::npos) ? es.substr(p) : es.substr(p, nl - p);
                    size_t b1 = ln.find('|'), b2 = (b1 != std::string::npos) ? ln.find('|', b1 + 1) : std::string::npos;
                    if (b2 != std::string::npos && (kvFilter.empty() || ln.find(kvFilter) != std::string::npos)) {
                        char row[512]{};
                        snprintf(row, sizeof(row), "  #%-5s %-24s %s\n", ln.substr(0, b1).c_str(), ln.substr(b1 + 1, b2 - b1 - 1).c_str(), ln.substr(b2 + 1).c_str());
                        body += row;
                    }
                    if (nl == std::string::npos) break;
                    p = nl + 1;
                }
            }
        } else {
            if (viewMode == 6) { body += "[CSSE Live Runtime API & Registry Explorer (" + std::string(alive ? "LIVE RUNTIME" : "OFFLINE - LAUNCH OPENMW") + ")]\n  Active SDK Version : " + GetKvVal(kvRows, "csse_sdk_ver", "offline") + "\n  Loaded Plugins     : " + GetKvVal(kvRows, "loadedPlugins", "offline") + "\n  Registered C++ Fns : " + GetKvVal(kvRows, "csse_native_funcs", "offline") + "\n  Console Commands   : " + GetKvVal(kvRows, "csse_console_cmds", "offline") + "\n  Shared Interfaces  : " + GetKvVal(kvRows, "csse_shared_ifaces", "offline") + "\n  LuaJIT C-VM Table  : csse.getVersion, csse.call, csse.resolve, csse.writeCoSave, csse.readCoSave, csse.isKeyDown, csse.consumeKey, csse.execConsole\n"; } else { body += "[SDK v6 Plugin Configs (OpenMW_Plugins\\*.ini)]\n" + ListPluginConfigs(kvFilter);
            body += "\n------------------------------------------------------------\n[Loader Log Tail (OpenMW_NativeLoader.log)]\n" + ReadLogTail(kvFilter); }
        }

        char frame[16384]{};
        snprintf(frame, sizeof(frame),
            "=== OpenMW_NativeLoader v2.24.1 Inspector [%s] ===\n"
            "Views: [1] Overview  [2] KV  [3] Plugins  [4] Events  [5] Config/Log  [6] API Explorer (Active: [%d])\n"
            "========================================================================\n%s"
            "========================================================================\n"
            "Actions: [B] Beep  [R] Reload  [F] Flash  [O] Overlay  [E] Ping  [P] PLGCMD  [I] Set INI  [T] Cap FPS\n"
            "Tools:   [S] Filter   [X] Clear   [D] Snapshot   [K] Clear Log   [C] Redraw   [Q] Quit\n",
            alive ? "CONNECTED" : "WAITING FOR OPENMW.EXE", viewMode, body.c_str());
        if (strcmp(frame, prevFrame) != 0) {
            if (strlen(frame) < strlen(prevFrame)) system("cls");
            strcpy(prevFrame, frame);
            COORD pos{ 0, 0 }; SetConsoleCursorPosition(hOut, pos);
            fwrite(frame, 1, strlen(frame), stdout); fflush(stdout);
        }
        Sleep(16);
    }
    CloseShm(hBridge, pBridge); CloseShm(hState, pState); CloseShm(hCmd, pCmd); CloseShm(hEvt, pEvt);
    return 0;
}
