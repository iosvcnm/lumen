// lumen ctxmenu — 下拉行右键的自绘圆角浮层菜单（替代原生 TrackPopupMenu）
//
// 为什么自绘：原生菜单是系统方角灰条，与 Lumen 下拉卡片 / 新拟物风格割裂。
// 这里用一个 WS_EX_LAYERED 的 WS_POPUP：GDI+ 抗锯齿画圆角卡片 + 1px 柔和描边 +
// 底部轻阴影，配色复用 g_pal / g_dark / g_dpi，随主题与 DPI 自适应。分辨率无关的
// UpdateLayeredWindow 呈现方式与主面板 PresentPanel 一致。
//
// 菜单结构（上区 / 分割线 / 下区）：
//   ✎  重命名…
//   ─────────────
//   ↺  恢复默认名称（无自定义名时置灰禁用）
// 交互：悬停行圆角胶囊高亮；点击触发；点外部 / Esc / 失活关闭。落盘不在这里做，
// 只返回选择码，由 panel.cpp 的 OnPanelRButtonUp 统一处理（避免模态循环期间重扫）。
#include "lumen.h"
#include <cmath>

namespace {

struct CtxState {
    HWND    hwnd = nullptr;
    bool    hasCustom = false;
    int     hover = -1;          // 0=重命名 1=恢复默认 -1=无
    int     result = 0;          // 0=取消 1=重命名 2=恢复默认
    bool    done = false;
    DWORD   born = 0;            // 弹出时刻：抑制初始激活抖动导致的 WA_INACTIVE 误关
    int     W = 0, H = 0;        // 窗口设备像素尺寸（含阴影留白）
    float   k = 1.f;             // 逻辑 → 设备缩放
    float   cardX = 0, cardY = 0, cardW = 0, cardH = 0;
    float   rowX = 0, rowW = 0, rowH = 0, rowY[2] = { 0, 0 }, divY = 0;
    HDC     memDC = nullptr;
    HBITMAP dib = nullptr;
    Bitmap* bmp = nullptr;
};
CtxState g_c;

// 按比例缩放颜色 alpha（用于柔化阴影）
Color WithA(Color c, float f) {
    int a = (int)(c.GetA() * f + 0.5f);
    if (a < 0) a = 0;
    if (a > 255) a = 255;
    return Color((BYTE)a, c.GetR(), c.GetG(), c.GetB());
}

// 单色细线铅笔图标（逻辑坐标，随外层的 ScaleTransform 缩放）
void DrawPencil(Graphics& g, float cx, float cy, Color c) {
    Pen p(c, 1.55f);
    p.SetStartCap(LineCapRound); p.SetEndCap(LineCapRound); p.SetLineJoin(LineJoinRound);
    const float s = 4.6f;
    PointF tip (cx - s * 0.62f, cy + s * 0.62f);   // 笔尖
    PointF back(cx + s * 0.52f, cy - s * 0.52f);   // 笔尾
    const float nx = 0.7071f, ny = 0.7071f;
    PointF b1(back.X + nx * 1.6f, back.Y + ny * 1.6f);
    PointF b2(back.X - nx * 1.6f, back.Y - ny * 1.6f);
    g.DrawLine(&p, b1, tip);
    g.DrawLine(&p, b2, tip);
    g.DrawLine(&p, b1, b2);
    PointF nib(cx - s * 0.98f, cy + s * 0.98f);
    g.DrawLine(&p, tip, nib);
}

// 单色细线「撤销/复位」环形箭头图标
void DrawReset(Graphics& g, float cx, float cy, Color c) {
    Pen p(c, 1.55f);
    p.SetStartCap(LineCapRound); p.SetEndCap(LineCapRound);
    const float r = 5.0f;
    g.DrawArc(&p, RectF(cx - r, cy - r, r * 2.f, r * 2.f), 115.f, 250.f);
    const float pi = 3.14159265f;
    float a = (115.f + 250.f) * pi / 180.f;       // 弧终点角
    PointF e(cx + r * cosf(a), cy + r * sinf(a));
    g.DrawLine(&p, e, PointF(e.X + 3.0f, e.Y + 0.8f));
    g.DrawLine(&p, e, PointF(e.X + 0.6f, e.Y - 3.0f));
}

void CleanupGfx() {
    delete g_c.bmp; g_c.bmp = nullptr;
    if (g_c.dib) { DeleteObject(g_c.dib); g_c.dib = nullptr; }
    if (g_c.memDC) { DeleteDC(g_c.memDC); g_c.memDC = nullptr; }
}

// 把整块菜单画到分层位图并 UpdateLayeredWindow
void Render() {
    if (!g_c.bmp || !g_c.hwnd) return;
    Graphics g(g_c.bmp);
    g.Clear(Color(0, 0, 0, 0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.ScaleTransform(g_c.k, g_c.k);

    const float cardX = g_c.cardX, cardY = g_c.cardY, cardW = g_c.cardW, cardH = g_c.cardH;
    const float M = cardX;                         // 四周阴影留白（逻辑）

    // 底部柔和阴影：由外向内叠加多层低透明度圆角矩形
    Color sh = g_pal.shadow;
    for (int i = (int)M; i >= 1; --i) {
        float f = (1.f - (float)i / (M + 1.f)) * 0.55f;
        float a = (float)sh.GetA() * f;
        if (a < 1.f) continue;
        GraphicsPath sp;
        RoundRect(sp, RectF(cardX - i + 1.f, cardY - i + 2.f, cardW + 2.f * i - 2.f, cardH + 2.f * i - 2.f),
                  11.f + i);
        SolidBrush sb(WithA(sh, f));
        g.FillPath(&sb, &sp);
    }

    // 卡片底 + 1px 柔和描边
    GraphicsPath cp;
    RoundRect(cp, RectF(cardX, cardY, cardW, cardH), 11.f);
    SolidBrush bg(g_pal.menuBg);
    g.FillPath(&bg, &cp);
    Pen be(g_pal.pillEdge, 1.f);
    g.DrawPath(&be, &cp);

    const wchar_t* labels[2] = { tr(S_RENAME), tr(S_RESTORENAME) };
    Font f(L"Microsoft YaHei UI", FS(13.f), FontStyleRegular, UnitPixel);
    StringFormat sf;
    sf.SetLineAlignment(StringAlignmentCenter);
    sf.SetFormatFlags(StringFormatFlagsNoWrap);

    for (int i = 0; i < 2; ++i) {
        bool disabled = (i == 1 && !g_c.hasCustom);
        RectF row(g_c.rowX, g_c.rowY[i], g_c.rowW, g_c.rowH);
        if (g_c.hover == i && !disabled) {         // 悬停胶囊高亮
            GraphicsPath hp;
            RoundRect(hp, row, g_c.rowH * 0.5f);
            SolidBrush hb(g_pal.menuHover);
            g.FillPath(&hb, &hp);
        }
        Color ic = disabled ? g_pal.hint : g_pal.sub;
        Color tc = disabled ? g_pal.hint : g_pal.text;
        float cy = row.Y + row.Height * 0.5f;
        float icx = row.X + 12.f;
        if (i == 0) DrawPencil(g, icx, cy, ic); else DrawReset(g, icx, cy, ic);
        SolidBrush tb(tc);
        g.DrawString(labels[i], -1, &f, RectF(row.X + 26.f, row.Y, row.Width - 30.f, row.Height), &sf, &tb);
    }

    // 分区水平细线（左右留白与图标/文字对齐）
    Pen dp(g_pal.pillEdge, 1.f);
    g.DrawLine(&dp, PointF(g_c.rowX + 8.f, g_c.divY), PointF(g_c.rowX + g_c.rowW - 8.f, g_c.divY));

    BLENDFUNCTION bf{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    POINT src{ 0, 0 };
    SIZE size{ g_c.W, g_c.H };
    HDC screen = GetDC(g_c.hwnd);
    UpdateLayeredWindow(g_c.hwnd, screen, nullptr, &size, g_c.memDC, &src, 0, &bf, ULW_ALPHA);
    ReleaseDC(g_c.hwnd, screen);
}

int HitRow(int lx, int ly) {
    for (int i = 0; i < 2; ++i) {
        if (lx >= g_c.rowX && lx <= g_c.rowX + g_c.rowW &&
            ly >= g_c.rowY[i] && ly <= g_c.rowY[i] + g_c.rowH) return i;
    }
    return -1;
}

LRESULT CALLBACK CtxProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_MOUSEMOVE: {
        int lx = (int)(GET_X_LPARAM(lp) / g_c.k), ly = (int)(GET_Y_LPARAM(lp) / g_c.k);
        int hov = HitRow(lx, ly);
        if (hov == 1 && !g_c.hasCustom) hov = -1;   // 禁用行不产生悬停
        if (hov != g_c.hover) { g_c.hover = hov; Render(); }
        TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, h, 0 };
        TrackMouseEvent(&tme);
        return 0;
    }
    case WM_MOUSELEAVE:
        if (g_c.hover != -1) { g_c.hover = -1; Render(); }
        return 0;
    case WM_LBUTTONUP: {
        int lx = (int)(GET_X_LPARAM(lp) / g_c.k), ly = (int)(GET_Y_LPARAM(lp) / g_c.k);
        int hov = HitRow(lx, ly);
        if (hov == 0)                          g_c.result = 1;
        else if (hov == 1 && g_c.hasCustom)    g_c.result = 2;
        g_c.done = true;                       // 命中禁用/空白也关闭
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) { g_c.done = true; return 0; }
        return 0;
    case WM_ACTIVATE:
        // 点外部即关闭；但刚弹出的极短窗口内忽略（避免激活切换抖动把自己关掉）
        if (LOWORD(wp) == WA_INACTIVE && GetTickCount() - g_c.born > 120) g_c.done = true;
        return 0;
    case WM_DESTROY:
        CleanupGfx();
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

} // namespace

// owner=调用方主面板；screenPt=弹出点（屏幕坐标，通常为右键光标）；hasCustom=当前显示器是否有自定义名
// 返回 1=重命名 2=恢复默认 0=取消。菜单为模态（嵌套消息循环），返回后调用方再执行动作。
int ShowMonitorContextMenu(HWND owner, POINT screenPt, bool hasCustom) {
    static bool reg = false;
    if (!reg) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = CtxProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
        wc.lpszClassName = L"LumenCtxMenu";
        RegisterClassExW(&wc);
        reg = true;
    }

    g_c = CtxState{};
    g_c.hasCustom = hasCustom;
    g_c.k = g_dpi / 96.0f * UI_SCALE;

    // 文本宽度决定卡片最小宽度（逻辑单位）
    float w1 = 0, w2 = 0;
    {
        Bitmap tmp(1, 1, PixelFormat32bppPARGB);
        Graphics mg(&tmp);
        Font f(L"Microsoft YaHei UI", FS(13.f), FontStyleRegular, UnitPixel);
        RectF bb;
        mg.MeasureString(tr(S_RENAME), -1, &f, PointF(0, 0), &bb);       w1 = bb.Width;
        mg.MeasureString(tr(S_RESTORENAME), -1, &f, PointF(0, 0), &bb);  w2 = bb.Width;
    }
    float maxW = (w1 > w2 ? w1 : w2);

    const float M = 9.f, PAD = 6.f, ROWH = 34.f, DGAP = 5.f;
    float rowW  = 26.f + maxW + 12.f;
    float cardW = rowW + 2.f * PAD;
    float cardH = 2.f * PAD + 2.f * ROWH + 2.f * DGAP + 1.f;
    g_c.cardX = M; g_c.cardY = M; g_c.cardW = cardW; g_c.cardH = cardH;
    g_c.rowX = M + PAD; g_c.rowW = rowW; g_c.rowH = ROWH;
    g_c.rowY[0] = M + PAD;
    g_c.divY    = M + PAD + ROWH + DGAP;
    g_c.rowY[1] = g_c.divY + 1.f + DGAP;

    int W = (int)ceilf((cardW + 2.f * M) * g_c.k);
    int H = (int)ceilf((cardH + 2.f * M) * g_c.k);
    if (W < 1) W = 1;
    if (H < 1) H = 1;
    g_c.W = W; g_c.H = H;

    // 摆位：卡片左上角对齐光标，避免越出工作区
    RECT wa{};
    MONITORINFO mi{}; mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(MonitorFromPoint(screenPt, MONITOR_DEFAULTTONEAREST), &mi)) wa = mi.rcWork;
    else { wa.left = 0; wa.top = 0; wa.right = GetSystemMetrics(SM_CXSCREEN); wa.bottom = GetSystemMetrics(SM_CYSCREEN); }
    int mpx = (int)ceilf(M * g_c.k);
    int cardPxW = (int)ceilf(cardW * g_c.k), cardPxH = (int)ceilf(cardH * g_c.k);
    int x = screenPt.x - mpx, y = screenPt.y - mpx;
    if (x + mpx + cardPxW > wa.right)  x = wa.right - cardPxW - mpx;
    if (y + mpx + cardPxH > wa.bottom) y = wa.bottom - cardPxH - mpx;
    if (x + mpx < wa.left)  x = wa.left - mpx;
    if (y + mpx < wa.top)   y = wa.top - mpx;

    g_c.hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED, L"LumenCtxMenu", L"",
                               WS_POPUP, x, y, W, H, owner, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!g_c.hwnd) return 0;

    // 32bpp PARGB DIB 承载整块菜单
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = W;
    bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HDC screen = GetDC(g_c.hwnd);
    g_c.memDC = CreateCompatibleDC(screen);
    g_c.dib = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(g_c.hwnd, screen);
    if (!g_c.memDC || !g_c.dib || !bits) { CleanupGfx(); DestroyWindow(g_c.hwnd); g_c.hwnd = nullptr; return 0; }
    SelectObject(g_c.memDC, g_c.dib);
    g_c.bmp = new Bitmap(W, H, W * 4, PixelFormat32bppPARGB, (BYTE*)bits);

    Render();
    g_c.born = GetTickCount();
    ShowWindow(g_c.hwnd, SW_SHOW);
    ForceForeground(g_c.hwnd);
    SetFocus(g_c.hwnd);

    MSG m;
    while (!g_c.done && GetMessageW(&m, nullptr, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }

    int result = g_c.result;
    if (g_c.hwnd) { DestroyWindow(g_c.hwnd); g_c.hwnd = nullptr; }
    return result;
}
