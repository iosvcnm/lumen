// 开发辅助：一条进程内完成「开面板 → 截主面板 → 真实点击齿轮进设置页 → 截设置页」
//   snap <main.bmp> <settings.bmp>
// 面板 WM_SHOW 拉起后可能拿不到前台（ForceForeground 受系统前台锁限制），
// 600ms 后自动隐藏；用一次 SendInput 真实点击齿轮既进设置页又合法取得前台。
#include "common.h"

static void RealClickAt(int sx, int sy) {           // 屏幕绝对坐标
    POINT pt = { sx, sy };
    SetCursorPos(pt.x, pt.y);
    Sleep(60);
    INPUT in[2]{};
    in[0].type = INPUT_MOUSE; in[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    in[1].type = INPUT_MOUSE; in[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(2, in, sizeof(INPUT));
    Sleep(80);
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) return 2;
    HWND msg = FindWindowW(L"LumenMsgWnd", nullptr);
    if (!msg) { wprintf(L"NOAPP\n"); return 3; }
    PostMessageW(msg, WM_APP + 2, 0, 0);      // WM_SHOW：展开面板
    Sleep(300);
    HWND h = FindWindowW(L"LumenPanelWnd", nullptr);
    if (!h) { wprintf(L"NOPANEL\n"); return 3; }
    SnapWnd(h, argv[1]);
    RECT rc; GetWindowRect(h, &rc);
    // 齿轮按钮：逻辑 (230,528) × 0.86 ≈ 物理 (198,454)，加面板左上角 = 屏幕坐标
    RealClickAt(rc.left + 198, rc.top + 454);
    h = FindWindowW(L"LumenPanelWnd", nullptr);          // 真实点击后重新取句柄
    if (!h) { wprintf(L"NOPANEL2\n"); return 3; }
    Sleep(350);
    SnapWnd(h, argv[2]);
    return 0;
}
