// 开发辅助：在指定屏幕坐标上向面板发滚轮（lParam 带真实屏幕坐标，模拟真实滚轮）
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
int wmain(int argc, wchar_t** argv){
    HWND h = FindWindowW(L"LumenPanelWnd", nullptr);
    if (!h) { wprintf(L"no panel\n"); return 1; }
    POINT pt{};
    if (argc >= 3) { pt.x = _wtoi(argv[1]); pt.y = _wtoi(argv[2]); }
    else GetCursorPos(&pt);
    int delta = (argc > 3 && argv[3][0] == L'-') ? -WHEEL_DELTA : WHEEL_DELTA;
    PostMessageW(h, WM_MOUSEWHEEL, MAKEWPARAM(0, (short)delta), MAKELPARAM(pt.x, pt.y));
    wprintf(L"wheel %d at %ld,%ld\n", delta, pt.x, pt.y);
    return 0;
}
