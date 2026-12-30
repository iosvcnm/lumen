// tools/common.h — 回归工具共用样板（header-only）：假点击 / 滚轮 / 截图 / 注册表读取
// 各工具 #include "common.h" 即可，避免同一实现抄 N 份；要改行为只改这里。
#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

// Per-Monitor DPI v2 感知：工具的窗口/坐标换算按物理像素思考（shot 用物理屏坐标、
// click 的 lp 是面板窗口的客户区物理坐标），不声明感知时系统按 96dpi 虚拟化，
// 125% 等高分屏下 CopyFromScreen 区域和窗口矩形都会错位。在 wmain 第一行调用。
static void EnablePMv2() {
    SetProcessDPIAware();   // 兜底：极老系统无下述 API 时至少保持系统级感知
    typedef BOOL(WINAPI* PFN_CTX)(HANDLE);
    auto setctx = (PFN_CTX)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"),
                                                 "SetProcessDpiAwarenessContext");
    if (setctx) setctx((HANDLE)-4);   // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
}

// PostMessage 假点击（不转移焦点、不碰真实鼠标），面板/设置页任意控件可用
static void Click(HWND h, int x, int y) {
    LPARAM lp = MAKELPARAM(x, y);
    PostMessageW(h, WM_MOUSEMOVE, 0, lp);
    PostMessageW(h, WM_LBUTTONDOWN, MK_LBUTTON, lp);
    PostMessageW(h, WM_LBUTTONUP, 0, lp);
}

// PostMessage 假滚轮（delta ±120 为一格）
static void Wheel(HWND h, int delta) {
    PostMessageW(h, WM_MOUSEWHEEL, MAKEWPARAM(0, (short)delta), 0);
}

// 截屏幕矩形 → 32bpp BMP（SRCCOPY|CAPTUREBLT 含分层窗口），成功输出一行坐标日志
static void SnapRect(const wchar_t* path, int x, int y, int w, int h) {
    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);
    BitBlt(mem, 0, 0, w, h, screen, x, y, SRCCOPY | CAPTUREBLT);
    SelectObject(mem, old);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    DWORD size = (DWORD)w * 4 * h;
    BYTE* bits = (BYTE*)malloc(size);
    GetDIBits(mem, bmp, 0, h, bits, &bi, DIB_RGB_COLORS);
    BITMAPFILEHEADER fh{};
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof(fh) + sizeof(BITMAPINFOHEADER);
    fh.bfSize = fh.bfOffBits + size;
    FILE* f = _wfopen(path, L"wb");
    if (f) {
        fwrite(&fh, sizeof(fh), 1, f);
        fwrite(&bi.bmiHeader, sizeof(BITMAPINFOHEADER), 1, f);
        fwrite(bits, size, 1, f);
        fclose(f);
        wprintf(L"%ls %dx%d at %d,%d\n", path, w, h, x, y);
    }
    free(bits);
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
}

// 截窗口当前矩形 → BMP（面板/OSD 等弹出窗口用）
static void SnapWnd(HWND h, const wchar_t* path) {
    RECT rc; GetWindowRect(h, &rc);
    SnapRect(path, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top);
}

// 读 HKCU\Software\lumen 下一个 REG_DWORD，读取失败返回 -1
static int RegRead(const wchar_t* name) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\lumen", 0, KEY_READ, &k) != ERROR_SUCCESS) return -1;
    DWORD v = 0, n = sizeof(DWORD), t = REG_DWORD;
    LONG r = RegQueryValueExW(k, name, nullptr, &t, (BYTE*)&v, &n);
    RegCloseKey(k);
    return r == ERROR_SUCCESS ? (int)v : -1;
}
