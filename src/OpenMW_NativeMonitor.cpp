#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <conio.h>
#include <cstdio>
#include <cstring>
#include <cstdint>

static void SendExtCmd(uint32_t& seq, const char* cmd) {
    HANDLE hc = OpenFileMappingA(FILE_MAP_WRITE, FALSE, "Local\\OpenMW_NativeCmd");
    if (!hc) return;
    if (char* pc = (char*)MapViewOfFile(hc, FILE_MAP_WRITE, 0, 0, 1024)) {
        snprintf(pc, 1024, "%u:%s", ++seq, cmd);
        UnmapViewOfFile(pc);
    }
    CloseHandle(hc);
}

int main() {
    SetConsoleTitleA("OpenMW_NativeLoader v0.8-wip - Two-Way Shared Memory Monitor");
    printf("Waiting for OpenMW + OpenMW_LuaBridge.dll (Press Ctrl+C to exit)...\n\n");
    HANDLE hMap = nullptr; const char* pView = nullptr; char prev[4096] = {0}; uint32_t seq = 100;
    while (true) {
        if (!hMap) {
            hMap = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\OpenMW_NativeBridge");
            if (hMap) pView = (const char*)MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, 4096);
        }
        if (_kbhit()) {
            int ch = _getch();
            if (ch == 'b' || ch == 'B') SendExtCmd(seq, "BEEP|800|80");
            else if (ch == 'r' || ch == 'R') SendExtCmd(seq, "RELOAD_DLLS");
            else if (ch == 'f' || ch == 'F') SendExtCmd(seq, "FLASH");
        }
        if (pView && strncmp(prev, pView, 4095) != 0) {
            strncpy(prev, pView, 4095); prev[4095] = 0;
            COORD pos{0, 0}; SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), pos);
            printf("=== OpenMW_NativeLoader v0.8-wip Shared Memory Monitor ===\n\n%s\n------------------------------------------------------------\nHotkeys: [B] Beep  [R] Hot-Reload DLLs  [F] Flash  [Ctrl+C] Quit   \n\n\n", prev);
        }
        Sleep(16);
    }
    return 0;
}