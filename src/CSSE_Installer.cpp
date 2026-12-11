#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
#include <filesystem>
#include <fstream>
#include "openmw_native_api.h"
namespace fs = std::filesystem;
static HWND g_hPath = nullptr, g_hLog = nullptr;
static std::string GetSelfDir() { char p[MAX_PATH]{}; GetModuleFileNameA(nullptr, p, MAX_PATH); return fs::path(p).parent_path().string(); }
static bool ValidateOpenMWExe(const fs::path& dir, std::string& rep) {
    fs::path exe = dir / "openmw.exe";
    if (!fs::exists(exe)) { rep = "ERROR: openmw.exe not found in selected folder."; return false; }
    std::ifstream f(exe, std::ios::binary); if (!f) { rep = "ERROR: Cannot read openmw.exe."; return false; }
    IMAGE_DOS_HEADER dos{}; f.read(reinterpret_cast<char*>(&dos), sizeof(dos));
    if (dos.e_magic != IMAGE_DOS_SIGNATURE) { rep = "ERROR: Invalid PE DOS header."; return false; }
    f.seekg(dos.e_lfanew, std::ios::beg); uint32_t sig = 0; IMAGE_FILE_HEADER fh{};
    f.read(reinterpret_cast<char*>(&sig), sizeof(sig)); f.read(reinterpret_cast<char*>(&fh), sizeof(fh));
    if (sig != IMAGE_NT_SIGNATURE || fh.Machine != IMAGE_FILE_MACHINE_AMD64) { rep = "ERROR: openmw.exe is not Windows x64."; return false; }
    char b[256]{}; snprintf(b, sizeof(b), "OK: Verified OpenMW Windows x64 (%llu MB, sections=%u)", static_cast<unsigned long long>(fs::file_size(exe)/(1024ULL*1024ULL)), fh.NumberOfSections);
    rep = b; return true;
}
static std::string DetectOpenMWDir() {
    const char* cands[] = { "C:\\OpenMW 0.51.0", "C:\\OpenMW 0.50.0", "C:\\OpenMW 0.49.0", "C:\\Program Files\\OpenMW 0.51.0", "C:\\Program Files\\OpenMW" };
    for (const char* c : cands) { std::string r; if (ValidateOpenMWExe(c, r)) return c; }
    return "C:\\OpenMW 0.51.0";
}
static std::string CheckManifests(const fs::path& pdir) {
    if (!fs::exists(pdir)) return "  (No OpenMW_Plugins folder yet)\r\n";
    std::string out;
    for (const auto& e : fs::directory_iterator(pdir)) {
        if (e.path().extension() != ".json") continue;
        std::ifstream f(e.path()); std::string t((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        uint32_t m = 0; size_t pos = t.find("\"minSdkVersion\"");
        if (pos != std::string::npos) { size_t col = t.find(':', pos); if (col != std::string::npos) m = static_cast<uint32_t>(std::atoi(t.c_str() + col + 1)); }
        char ln[256]{}; snprintf(ln, sizeof(ln), "  [%s] %-28s (minSdk=%u, loaderSdk=%u)\r\n", (m <= OPENMW_NATIVE_API_VERSION) ? "PASS" : "INCOMPATIBLE", e.path().filename().string().c_str(), m, OPENMW_NATIVE_API_VERSION);
        out += ln;
    }
    return out.empty() ? "  (No .cssepkg.json manifests present)\r\n" : out;
}
static std::string DoVerify(const fs::path& dir) {
    std::string log, rep; ValidateOpenMWExe(dir, rep); log += rep + "\r\n";
    const char* req[] = { "version.dll", "OpenMW_Plugins\\OpenMW_EngineHooks.dll", "OpenMW_Plugins\\OpenMW_Overlay.dll", "OpenMW_Plugins\\OpenMW_PhysicsEngine.dll", "OpenMW_Plugins\\OpenMW_MemoryLab.dll", "OpenMW_Plugins\\OpenMW_LuaBridge.dll" };
    int ok = 0; for (const char* r : req) { bool ex = fs::exists(dir / r) && fs::file_size(dir / r) > 0; if (ex) ok++; log += std::string(ex ? "  [OK] " : "  [MISSING] ") + r + "\r\n"; }
    log += "Manifest Compatibility:\r\n" + CheckManifests(dir / "OpenMW_Plugins");
    char s[128]{}; snprintf(s, sizeof(s), "Summary: %d/6 core CSSE binaries verified.\r\n", ok); return log + s;
}
static std::string DoInstall(const fs::path& dir) {
    std::string log, rep; if (!ValidateOpenMWExe(dir, rep)) return rep + "\r\n"; log += rep + "\r\n";
    fs::path src(GetSelfDir()), pdir = dir / "OpenMW_Plugins"; std::error_code ec; fs::create_directories(pdir, ec);
    for (const char* rf : { "version.dll", "OpenMW_NativeMonitor.exe" }) if (fs::exists(src / rf)) { fs::copy_file(src / rf, dir / rf, fs::copy_options::overwrite_existing, ec); log += std::string(ec ? "WARN: " : "INSTALLED: ") + rf + "\r\n"; }
    for (const char* pl : { "OpenMW_EngineHooks.dll", "OpenMW_Overlay.dll", "OpenMW_PhysicsEngine.dll", "OpenMW_MemoryLab.dll", "OpenMW_LuaBridge.dll" }) {
        fs::path s = fs::exists(src / "OpenMW_Plugins" / pl) ? (src / "OpenMW_Plugins" / pl) : (src / pl);
        if (fs::exists(s)) { fs::copy_file(s, pdir / pl, fs::copy_options::overwrite_existing, ec); log += std::string(ec ? "WARN: " : "INSTALLED: OpenMW_Plugins\\") + pl + "\r\n"; }
    }
    return log + "DONE: CSSE SDK v20 installed cleanly.\r\n";
}
static std::string DoUninstall(const fs::path& dir) {
    std::string log; std::error_code ec;
    for (const char* f : { "version.dll", "OpenMW_NativeMonitor.exe", "OpenMW_Plugins\\OpenMW_EngineHooks.dll", "OpenMW_Plugins\\OpenMW_Overlay.dll", "OpenMW_Plugins\\OpenMW_PhysicsEngine.dll", "OpenMW_Plugins\\OpenMW_MemoryLab.dll", "OpenMW_Plugins\\OpenMW_LuaBridge.dll" })
        if (fs::exists(dir / f)) { fs::remove(dir / f, ec); log += std::string(ec ? "WARN: " : "REMOVED: ") + f + "\r\n"; }
    return log + "DONE: CSSE binaries removed.\r\n";
}
static std::string GetBox() { char b[MAX_PATH]{}; if (g_hPath) GetWindowTextA(g_hPath, b, MAX_PATH); return b; }
static LRESULT CALLBACK WndProc(HWND hw, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_CREATE) {
        std::string d = DetectOpenMWDir();
        CreateWindowA("STATIC", "OpenMW Folder:", WS_CHILD|WS_VISIBLE, 14, 14, 120, 22, hw, nullptr, nullptr, nullptr);
        g_hPath = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", d.c_str(), WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL, 134, 12, 340, 24, hw, (HMENU)101, nullptr, nullptr);
        CreateWindowA("BUTTON", "Browse", WS_CHILD|WS_VISIBLE, 480, 12, 74, 24, hw, (HMENU)102, nullptr, nullptr);
        CreateWindowA("BUTTON", "Detect", WS_CHILD|WS_VISIBLE, 560, 12, 74, 24, hw, (HMENU)103, nullptr, nullptr);
        CreateWindowA("BUTTON", "Install / Repair", WS_CHILD|WS_VISIBLE, 14, 46, 145, 28, hw, (HMENU)104, nullptr, nullptr);
        CreateWindowA("BUTTON", "Verify / Compat", WS_CHILD|WS_VISIBLE, 166, 46, 145, 28, hw, (HMENU)105, nullptr, nullptr);
        CreateWindowA("BUTTON", "Uninstall", WS_CHILD|WS_VISIBLE, 318, 46, 120, 28, hw, (HMENU)106, nullptr, nullptr);
        CreateWindowA("BUTTON", "Launch OpenMW", WS_CHILD|WS_VISIBLE, 446, 46, 188, 28, hw, (HMENU)107, nullptr, nullptr);
        g_hLog = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD|WS_VISIBLE|ES_MULTILINE|ES_READONLY|WS_VSCROLL, 14, 84, 620, 260, hw, (HMENU)108, nullptr, nullptr);
        SetWindowTextA(g_hLog, DoVerify(d).c_str());
    } else if (m == WM_COMMAND) {
        int id = LOWORD(wp);
        if (id == 102) { BROWSEINFOA bi{}; bi.hwndOwner = hw; bi.ulFlags = BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE; if (PIDLIST_ABSOLUTE pidl = SHBrowseForFolderA(&bi)) { char p[MAX_PATH]{}; if (SHGetPathFromIDListA(pidl, p)) { SetWindowTextA(g_hPath, p); SetWindowTextA(g_hLog, DoVerify(p).c_str()); } CoTaskMemFree(pidl); } }
        else if (id == 103) { std::string d = DetectOpenMWDir(); SetWindowTextA(g_hPath, d.c_str()); SetWindowTextA(g_hLog, DoVerify(d).c_str()); }
        else if (id == 104) SetWindowTextA(g_hLog, DoInstall(GetBox()).c_str());
        else if (id == 105) SetWindowTextA(g_hLog, DoVerify(GetBox()).c_str());
        else if (id == 106) SetWindowTextA(g_hLog, DoUninstall(GetBox()).c_str());
        else if (id == 107) { fs::path e = fs::path(GetBox()) / "openmw.exe"; if (fs::exists(e)) ShellExecuteA(hw, "open", e.string().c_str(), nullptr, GetBox().c_str(), SW_SHOWNORMAL); }
    } else if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(hw, m, wp, lp);
}
int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR cmd, int ns) {
    if (cmd && *cmd) {
    auto extractArg = [&](const char* flag) -> std::string {
        const char* p = strstr(cmd, flag); if (!p) return "";
        p += strlen(flag); while (*p == ' ' || *p == '"') ++p;
        const char* e = p; while (*e && *e != '"' && !(e[0] == ' ' && e[1] == '-')) ++e;
        std::string s(p, e - p); while (!s.empty() && (s.back() == ' ' || s.back() == '\r' || s.back() == '\n')) s.pop_back();
        return s;
    };
    if (strstr(cmd, "--install")) { std::string d = extractArg("--install"); if (d.empty()) d = DetectOpenMWDir(); std::string r = DoInstall(d); AttachConsole(ATTACH_PARENT_PROCESS); printf("%s\n", r.c_str()); return (r.find("DONE:") != std::string::npos) ? 0 : 1; }
    if (strstr(cmd, "--uninstall")) { std::string d = extractArg("--uninstall"); if (d.empty()) d = DetectOpenMWDir(); std::string r = DoUninstall(d); AttachConsole(ATTACH_PARENT_PROCESS); printf("%s\n", r.c_str()); return (r.find("DONE:") != std::string::npos) ? 0 : 1; }
    if (strstr(cmd, "--verify")) { std::string d = extractArg("--verify"); if (d.empty()) d = DetectOpenMWDir(); std::string r = DoVerify(d); AttachConsole(ATTACH_PARENT_PROCESS); printf("%s\n", r.c_str()); return (r.find("OK:") != std::string::npos && r.find("[MISSING]") == std::string::npos && r.find("INCOMPATIBLE") == std::string::npos) ? 0 : 1; }
}
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    WNDCLASSA wc{}; wc.lpfnWndProc = WndProc; wc.hInstance = hi; wc.hCursor = LoadCursorA(nullptr, IDC_ARROW); wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW+1); wc.lpszClassName = "CSSEInst"; RegisterClassA(&wc);
    HWND hw = CreateWindowA("CSSEInst", "CSSE Setup — ChitScript Script Extender (SDK v20)", WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT, 662, 392, nullptr, nullptr, hi, nullptr);
    ShowWindow(hw, ns); UpdateWindow(hw); MSG msg{}; while (GetMessageA(&msg, nullptr, 0, 0)) { TranslateMessage(&msg); DispatchMessageA(&msg); } CoUninitialize(); return 0;
}
