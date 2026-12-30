// 开发辅助：抓屏或抓指定区域，输出 BMP
#include "common.h"

int wmain(int argc, wchar_t** argv) {
    EnablePMv2();
    SetProcessDPIAware();
    const wchar_t* out = (argc > 1) ? argv[1] : L"shot.bmp";
    int x = 0, y = 0;
    int w = GetSystemMetrics(SM_CXSCREEN);
    int h = GetSystemMetrics(SM_CYSCREEN);
    if (argc >= 6) {
        x = _wtoi(argv[2]); y = _wtoi(argv[3]);
        w = _wtoi(argv[4]); h = _wtoi(argv[5]);
    }
    SnapRect(out, x, y, w, h);
    return 0;
}
