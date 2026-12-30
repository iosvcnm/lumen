// 开发辅助：设置页滚动后点击回归 + 通用「点击即截图」驱动
//   sclick seq <shot1.bmp> <shot2.bmp>   进设置页 → 滚 3 档 → 截图 → 点滚动后应命中的开关 → 截图 → 读 WheelTray
//   sclick click <x> <y> [shot.bmp]      面板物理坐标假点击（PostMessage，不抢焦点），可选截图
#include "common.h"

static void Shot(HWND h, const wchar_t* out) {
    SnapWnd(h, out);
}

int wmain(int argc, wchar_t** argv) {
    EnablePMv2();
    if (argc < 2) return 2;
    HWND h = FindWindowW(L"LumenPanelWnd", nullptr);
    if (!h) { wprintf(L"NOPANEL\n"); return 3; }

    if (!_wcsicmp(argv[1], L"seq")) {
        if (argc < 4) return 2;
        Click(h, 198, 454);                       // 主面板第 3 个快捷按钮 → 设置页
        Sleep(400);
        Wheel(h, -120); Wheel(h, -120); Wheel(h, -120);
        Sleep(500);                               // 缓动到位
        Shot(h, argv[2]);
        Click(h, 294, 287);                       // 滚 156 逻辑 px 后托盘滚轮开关应在 (294,287) 物理
        Sleep(400);
        Shot(h, argv[3]);
        wprintf(L"WheelTray=%d\n", RegRead(L"WheelTray"));
    } else if (!_wcsicmp(argv[1], L"stepper")) {
        if (argc < 3) return 2;
        Click(h, 198, 454);                       // 设置页
        Sleep(400);
        Click(h, 183, 304);                       // DDC 间隔 +（逻辑 (213,354)）
        Click(h, 161, 216);                       // 开始时间 +（逻辑 (187,251)）
        Click(h, 300, 216);                       // 亮度差 +（逻辑 (349,251)）
        Sleep(400);
        Shot(h, argv[2]);
        wprintf(L"DdcDelay=%d AutoStartH=%d DayPct=%d Step=%d\n",
                RegRead(L"DdcDelay"), RegRead(L"AutoStartH"), RegRead(L"DayPct"), RegRead(L"Step"));
    } else if (!_wcsicmp(argv[1], L"wheeln")) {
        if (argc < 4) return 2;
        Click(h, 198, 454);                       // 重开设置页（滚动归零）
        Sleep(400);
        int n = _wtoi(argv[2]);
        for (int i = 0; i < n; ++i) { Wheel(h, -120); Sleep(350); }   // 每档等缓动完成
        Sleep(300);
        Shot(h, argv[3]);
        wprintf(L"wheels=%d done\n", n);
    } else if (!_wcsicmp(argv[1], L"seq2")) {
        if (argc < 4) return 2;
        Click(h, 198, 454);                       // 设置页
        Sleep(400);
        Click(h, 172, 395);                       // 展开「鼠标与键盘」组（hdr2 位于 (200,460) 逻辑）
        Sleep(400);
        Wheel(h, -120); Wheel(h, -120); Wheel(h, -120);   // 滚 156 逻辑 px
        Sleep(500);
        Shot(h, argv[2]);
        Click(h, 294, 287);                       // 滚动后托盘滚轮开关应在此
        Sleep(400);
        Shot(h, argv[3]);
        wprintf(L"WheelTray=%d\n", RegRead(L"WheelTray"));
    } else if (!_wcsicmp(argv[1], L"wheelv")) {
        if (argc < 3) return 2;
        int d = _wtoi(argv[2]);
        Wheel(h, d);
        wprintf(L"wheelv %d sent\n", d);
        if (argc > 3) { Sleep(600); Shot(h, argv[3]); }
    } else if (!_wcsicmp(argv[1], L"click")) {
        if (argc < 4) return 2;
        int x = _wtoi(argv[2]), y = _wtoi(argv[3]);
        Click(h, x, y);
        wprintf(L"clicked %d,%d\n", x, y);
        if (argc > 4) { Sleep(400); Shot(h, argv[4]); }
    }
    return 0;
}
