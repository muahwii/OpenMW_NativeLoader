#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <conio.h>
#include <cstdio>
#include <cstring>
#include <cstdint>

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
    if (char* pc = (char*)MapViewOfFile(hc, FILE_MAP_WRITE, 0, 0, 1024)) {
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
        if (hMap) pView = (const char*)MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, sz);
    }
    if (pView) {
        memcpy(out, pView, outSz - 1);
        out[outSz - 1] = 0;
    } else {
        out[0] = 0;
    }
}

int main() {
    SetConsoleTitleA("OpenMW_NativeLoader v1.25.0 - Shared Memory Monitor");
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO ci{ 1, FALSE }; SetConsoleCursorInfo(hOut, &ci);
    system("cls");

    HANDLE hBridge = nullptr, hState = nullptr, hCmd = nullptr;
    const char *pBridge = nullptr, *pState = nullptr, *pCmd = nullptr;
    char curB[4096]{}, curS[4096]{}, curC[1024]{}, lastC[1024]{}, prevFrame[9600]{};
    uint32_t seq = 100, cmdCount = 0;
    bool wasAlive = false;

    while (true) {
        bool alive = IsOpenMWRunning();
        if (!alive && (wasAlive || hBridge || hState || hCmd)) {
            CloseShm(hBridge, pBridge);
            CloseShm(hState, pState);
            CloseShm(hCmd, pCmd);
            lastC[0] = 0; cmdCount = 0;
        }
        wasAlive = alive;

        if (alive) {
            ReadShm(hBridge, pBridge, "Local\\OpenMW_NativeBridge", 4096, curB, sizeof(curB));
            ReadShm(hState, pState, "Local\\OpenMW_PluginState", 4096, curS, sizeof(curS));
            ReadShm(hCmd, pCmd, "Local\\OpenMW_PluginCmd", 1024, curC, sizeof(curC));
        } else {
            curB[0] = 0; curS[0] = 0; curC[0] = 0;
        }

        if (curC[0] && strcmp(curC, lastC) != 0) {
            if (lastC[0] != 0) cmdCount++;
            strcpy(lastC, curC);
        }

        if (_kbhit()) {
            int ch = _getch();
            if (ch == 'b' || ch == 'B') SendExtCmd(seq, "BEEP|800|80");
            else if (ch == 'r' || ch == 'R') SendExtCmd(seq, "RELOAD_DLLS");
            else if (ch == 'f' || ch == 'F') SendExtCmd(seq, "FLASH");
            else if (ch == 'c' || ch == 'C') { system("cls"); prevFrame[0] = 0; }
            else if (ch == 'q' || ch == 'Q') break;
        }

        char frame[9600]{};
        snprintf(frame, sizeof(frame),
            "=== OpenMW_NativeLoader v1.25.0 Shared Memory Monitor ===\n\n"
            "[Bridge State] (%s)\n%s\n"
            "------------------------------------------------------------\n"
            "[Plugin State (Local\\OpenMW_PluginState)]\n%s\n"
            "------------------------------------------------------------\n"
            "[Plugin Cmds: %u] Last: %s\n"
            "------------------------------------------------------------\n"
            "Hotkeys: [B] Beep  [R] Reload DLLs  [F] Flash  [C] Clear  [Q] Quit   \n",
            alive ? "CONNECTED" : "WAITING FOR OPENMW.EXE",
            curB[0] ? curB : "(waiting for Local\\OpenMW_NativeBridge...)",
            curS[0] ? curS : "(none)",
            cmdCount,
            curC[0] ? curC : "(none)");

        if (strcmp(frame, prevFrame) != 0) {
            if (strlen(frame) < strlen(prevFrame)) system("cls");
            strcpy(prevFrame, frame);
            COORD pos{ 0, 0 }; SetConsoleCursorPosition(hOut, pos);
            fwrite(frame, 1, strlen(frame), stdout);
            fflush(stdout);
        }
        Sleep(16);
    }
    CloseShm(hBridge, pBridge);
    CloseShm(hState, pState);
    CloseShm(hCmd, pCmd);
    return 0;
}