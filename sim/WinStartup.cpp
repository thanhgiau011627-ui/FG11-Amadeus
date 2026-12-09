#include "WinStartup.h"
#include <stdio.h>
#include <string>

#if defined(_WIN32)
#include <windows.h>

static const char *RUN_KEY   = "Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const char *RUN_VALUE = "FG11Amadeus";

static std::string dataDir() {
    char buf[MAX_PATH];
    DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", buf, MAX_PATH);
    std::string base = (n > 0 && n < MAX_PATH) ? buf : ".";
    return base + "\\FG11Amadeus";
}
static std::string exePath() {
    char buf[MAX_PATH];
    DWORD n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    return std::string(buf, n);
}
static std::string dirOf(const std::string &p) {
    size_t i = p.find_last_of("\\/");
    return i == std::string::npos ? "." : p.substr(0, i);
}
static bool sameFile(const std::string &a, const std::string &b) {
    return _stricmp(a.c_str(), b.c_str()) == 0;
}

bool winStartupInstall() {
    std::string dst = dataDir();
    CreateDirectoryA(dst.c_str(), nullptr);

    std::string exe = exePath(), srcDir = dirOf(exe);
    std::string dstExe = dst + "\\program.exe";
    if (!sameFile(srcDir, dst)) {
        if (!CopyFileA(exe.c_str(), dstExe.c_str(), FALSE)) {
            printf("[Startup] Khong chep duoc program.exe sang %s (loi %lu). Hay tat widget dang chay roi thu lai.\n", dst.c_str(), GetLastError());
            return false;
        }
        WIN32_FIND_DATAA fd;                                  // chép luôn các DLL nằm cạnh exe (SDL2.dll, libstdc++...)
        HANDLE h = FindFirstFileA((srcDir + "\\*.dll").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                CopyFileA((srcDir + "\\" + fd.cFileName).c_str(), (dst + "\\" + fd.cFileName).c_str(), FALSE);
            } while (FindNextFileA(h, &fd));
            FindClose(h);
        }
    } else {
        dstExe = exe;
    }

    std::string cmd = "\"" + dstExe + "\" --widget";
    HKEY k;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, RUN_KEY, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS) {
        printf("[Startup] Khong mo duoc khoa Run cua Windows.\n");
        return false;
    }
    LONG r = RegSetValueExA(k, RUN_VALUE, 0, REG_SZ, (const BYTE *)cmd.c_str(), (DWORD)cmd.size() + 1);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS) { printf("[Startup] Khong ghi duoc khoa Run (loi %ld).\n", r); return false; }
    printf("[Startup] Da cai: %s\n[Startup] Widget se tu chay khi dang nhap Windows. Chay ngay: \"%s\" --widget\n", cmd.c_str(), dstExe.c_str());
    return true;
}

bool winStartupRemove() {
    HKEY k;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_SET_VALUE, &k) != ERROR_SUCCESS) return false;
    LONG r = RegDeleteValueA(k, RUN_VALUE);
    RegCloseKey(k);
    printf(r == ERROR_SUCCESS ? "[Startup] Da go khoi dong cung Windows.\n" : "[Startup] Chua cai (khong co gi de go).\n");
    return r == ERROR_SUCCESS;
}

bool winStartupInstalled() {
    HKEY k;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_QUERY_VALUE, &k) != ERROR_SUCCESS) return false;
    LONG r = RegQueryValueExA(k, RUN_VALUE, nullptr, nullptr, nullptr, nullptr);
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

bool winSingleInstance() {
    HANDLE m = CreateMutexA(nullptr, TRUE, "Local\\FG11AmadeusWidget");
    if (!m) return true;
    return GetLastError() != ERROR_ALREADY_EXISTS;           // giữ handle mở đến khi thoát tiến trình
}

void winHideConsole() { FreeConsole(); }

static HDC     s_memDc = nullptr;
static HBITMAP s_dib = nullptr, s_oldBmp = nullptr;
static uint32_t *s_bits = nullptr;
static int s_dw = 0, s_dh = 0;

bool winLayeredInit(void *hwnd) {
    HWND h = (HWND)hwnd;
    if (!h) return false;
    LONG_PTR ex = GetWindowLongPtrA(h, GWL_EXSTYLE);
    ex |= WS_EX_LAYERED | WS_EX_TOOLWINDOW;      // TOOLWINDOW: không có nút trên taskbar / Alt+Tab
    ex &= ~(LONG_PTR)WS_EX_APPWINDOW;
    ShowWindow(h, SW_HIDE);                      // đổi style cần ẩn/hiện lại để taskbar cập nhật
    SetWindowLongPtrA(h, GWL_EXSTYLE, ex);
    ShowWindow(h, SW_SHOWNA);
    return true;
}

void winLayeredPresent(void *hwnd, const uint16_t *fb, int w, int h, int zoom, uint16_t key) {
    HWND hw = (HWND)hwnd;
    if (!hw) return;
    int dw = w * zoom, dh = h * zoom;
    if (!s_dib || dw != s_dw || dh != s_dh) {
        if (s_dib) { SelectObject(s_memDc, s_oldBmp); DeleteObject(s_dib); }
        if (!s_memDc) s_memDc = CreateCompatibleDC(nullptr);
        BITMAPINFO bi = {};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = dw;
        bi.bmiHeader.biHeight = -dh;             // top-down
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        s_dib = CreateDIBSection(s_memDc, &bi, DIB_RGB_COLORS, (void **)&s_bits, nullptr, 0);
        if (!s_dib) return;
        s_oldBmp = (HBITMAP)SelectObject(s_memDc, s_dib);
        s_dw = dw; s_dh = dh;
    }
    for (int y = 0; y < dh; y++) {
        const uint16_t *src = fb + (y / zoom) * w;
        uint32_t *dst = s_bits + (size_t)y * dw;
        for (int x = 0; x < dw; x++) {
            uint16_t p = src[x / zoom];
            if (p == key) { dst[x] = 0x02000000u; continue; }   // alpha 2, màu 0 (premultiplied)
            uint32_t r = (p >> 11) & 31, g = (p >> 5) & 63, b = p & 31;
            r = (r << 3) | (r >> 2); g = (g << 2) | (g >> 4); b = (b << 3) | (b >> 2);
            dst[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    }
    SIZE sz = {dw, dh};
    POINT src0 = {0, 0};
    BLENDFUNCTION bf = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(hw, nullptr, nullptr, &sz, s_memDc, &src0, 0, &bf, ULW_ALPHA);
}

void winUseDataDir() {
    std::string d = dataDir();
    CreateDirectoryA(d.c_str(), nullptr);
    std::string f = d + "\\fg11_nvs.txt";
    _putenv_s("FG11_NVS", f.c_str());
}

#else  // không phải Windows

bool winStartupInstall()   { printf("[Startup] Chi ho tro Windows.\n"); return false; }
bool winStartupRemove()    { printf("[Startup] Chi ho tro Windows.\n"); return false; }
bool winStartupInstalled() { return false; }
bool winSingleInstance()   { return true; }
void winHideConsole()      {}
void winUseDataDir()       {}
bool winLayeredInit(void *) { return false; }
void winLayeredPresent(void *, const uint16_t *, int, int, int, uint16_t) {}

#endif
