// 开发辅助：把真实光标移到屏幕坐标（滚轮/悬停测试用）
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
int wmain(int argc, wchar_t** argv){
    if (argc < 3) return 2;
    SetCursorPos(_wtoi(argv[1]), _wtoi(argv[2]));
    POINT p{}; GetCursorPos(&p);
    wprintf(L"cursor %ld,%ld\n", p.x, p.y);
    return 0;
}
