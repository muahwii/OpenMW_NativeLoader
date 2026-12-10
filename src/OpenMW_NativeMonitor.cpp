#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstring>

int main() {
    SetConsoleTitleA("OpenMW_NativeLoader v0.7-wip - Shared Memory Telemetry Monitor");
    printf("=== OpenMW_NativeLoader Shared Memory Monitor (Local\\OpenMW_NativeBridge) ===\n");
    printf("Waiting for OpenMW + OpenMW_LuaBridge.dll (Press Ctrl+C to exit)...\n\n");

    HANDLE hMap = nullptr;
    const char* pView = nullptr;
    char prev[4096] = {0};

    while (true) {
        if (!hMap) {
            hMap = OpenFileMappingA(FILE_MAP_READ, FALSE, "Local\\OpenMW_NativeBridge");
            if (hMap) {
                pView = (const char*)MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, 4096);
                if (pView) printf("[CONNECTED] Attached to Local\\OpenMW_NativeBridge!\n------------------------------------------------------------\n");
            }
        }
        if (pView) {
            if (strncmp(prev, pView, 4095) != 0) {
                strncpy(prev, pView, 4095);
                prev[4095] = 0;
                COORD pos{0, 0}; SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), pos);
                printf("=== OpenMW_NativeLoader Shared Memory Monitor (LIVE) ===\n\n%s\n------------------------------------------------------------\n(Updating from RAM at 60Hz - Press Ctrl+C to exit)          \n\n\n\n", prev);
            }
        }
        Sleep(16);
    }
    return 0;
}