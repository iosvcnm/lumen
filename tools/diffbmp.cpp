// 开发辅助：逐字节对比两张同尺寸 BMP，输出差异像素数、占比与差异区域包围盒
//   diffbmp <a.bmp> <b.bmp> [grid 16]   grid=N 时按 N 行 N 列网格报告每个格子的差异数
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <vector>

static bool ReadBmp(const wchar_t* path, std::vector<BYTE>& px, int& w, int& h) {
    FILE* f = _wfopen(path, L"rb");
    if (!f) return false;
    BITMAPFILEHEADER fh{};
    BITMAPINFOHEADER ih{};
    if (fread(&fh, sizeof(fh), 1, f) != 1 || fh.bfType != 0x4D42) { fclose(f); return false; }
    if (fread(&ih, sizeof(ih), 1, f) != 1) { fclose(f); return false; }
    w = ih.biWidth; h = ih.biHeight;
    fseek(f, fh.bfOffBits, SEEK_SET);
    px.resize((size_t)w * 4 * h);
    bool ok = fread(px.data(), 1, px.size(), f) == px.size();
    fclose(f);
    return ok;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) { wprintf(L"usage: diffbmp a.bmp b.bmp [grid]\n"); return 2; }
    std::vector<BYTE> a, b;
    int w = 0, h = 0, w2 = 0, h2 = 0;
    if (!ReadBmp(argv[1], a, w, h) || !ReadBmp(argv[2], b, w2, h2)) { wprintf(L"read fail\n"); return 3; }
    if (w != w2 || h != h2) { wprintf(L"size differ: %dx%d vs %dx%d\n", w, h, w2, h2); return 4; }
    int diff = 0;
    int minx = w, maxx = -1, miny = h, maxy = -1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const BYTE* pa = &a[((size_t)y * w + x) * 4];
            const BYTE* pb = &b[((size_t)y * w + x) * 4];
            if (pa[0] != pb[0] || pa[1] != pb[1] || pa[2] != pb[2]) {
                ++diff;
                if (x < minx) minx = x;
                if (x > maxx) maxx = x;
                if (y < miny) miny = y;
                if (y > maxy) maxy = y;
            }
        }
    }
    wprintf(L"diff %d px (%.2f%%) bbox x[%d..%d] y[%d..%d]  (y=0 顶部)\n",
            diff, 100.0 * diff / w / h, minx, maxx, miny, maxy);
    if (argc > 4 && !_wcsicmp(argv[4], L"dump")) {
        int shown = 0;
        for (int y = 0; y < h && shown < 24; ++y)
            for (int x = 0; x < w && shown < 24; ++x) {
                const BYTE* pa = &a[((size_t)y * w + x) * 4];
                const BYTE* pb = &b[((size_t)y * w + x) * 4];
                if (pa[0] != pb[0] || pa[1] != pb[1] || pa[2] != pb[2]) {
                    wprintf(L"  (%d,%d) a={%d,%d,%d} b={%d,%d,%d}\n", x, y,
                            pa[2], pa[1], pa[0], pb[2], pb[1], pb[0]);
                    ++shown;
                }
            }
    }
    if (argc > 3) {
        int g = _wtoi(argv[3]);
        for (int gy = 0; gy < g; ++gy) {
            for (int gx = 0; gx < g; ++gx) {
                int x0 = w * gx / g, x1 = w * (gx + 1) / g;
                int y0 = h * gy / g, y1 = h * (gy + 1) / g;
                int c = 0;
                for (int y = y0; y < y1; ++y)
                    for (int x = x0; x < x1; ++x) {
                        const BYTE* pa = &a[((size_t)y * w + x) * 4];
                        const BYTE* pb = &b[((size_t)y * w + x) * 4];
                        if (pa[0] != pb[0] || pa[1] != pb[1] || pa[2] != pb[2]) ++c;
                    }
                if (c) wprintf(L"  cell(%d,%d) x%d-%d y%d-%d: %d\n", gx, gy, x0, x1 - 1, y0, y1 - 1, c);
            }
        }
    }
    return 0;
}
