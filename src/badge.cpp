// lumen badge — 任务栏数值贴片
#include "lumen.h"

bool TaskbarIsDark(){
    DWORD v = 1, n = sizeof(v), t = 0;
    if (RegGetValueW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            L"SystemUsesLightTheme", RRF_RT_REG_DWORD, &t, &v, &n) == ERROR_SUCCESS)
        return v == 0;
    return g_dark;
}

std::wstring BadgeMonitorName(){
    if (g_mons.empty()) return tr(S_NOCTRL);
    if (g_sel >= 0 && g_sel < (int)g_mons.size()) return DisplayName(g_mons[g_sel]);
    wchar_t b[64];
    swprintf(b, 64, tr(S_ALLMONFMT), (int)g_mons.size());
    return b;
}

int BadgeValue(){
    if (g_sel >= 0 && g_sel < (int)g_mons.size()) return g_mons[g_sel].pct;
    return g_val;
}

Color BadgeAccent(){
    bool tdark = TaskbarIsDark();
    if (g_dark)                                            // 夜间：月亮（琥珀）
        return tdark ? Color(255, 236, 190, 118) : Color(255, 170, 114, 46);
    return tdark ? Color(255, 174, 198, 228) : Color(255, 62, 92, 132);   // 日间：太阳（蓝）
}

Color BadgeTextColor(){
    return TaskbarIsDark() ? Color(255, 236, 242, 251) : Color(255, 38, 54, 76);
}


// 公共 ULW 呈现：逐像素透明，没有底框；draw 在 96 DPI 逻辑坐标里绘制
template <typename DrawFn>
static bool PresentLayered(HWND hwnd, int w, int h, DrawFn draw) {
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;             // top-down，与 GDI+ 行序一致
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HDC screen = GetDC(hwnd);
    HDC mem = CreateCompatibleDC(screen);
    HBITMAP dib = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!mem || !dib) {
        if (mem) DeleteDC(mem);
        if (dib) DeleteObject(dib);
        ReleaseDC(hwnd, screen);
        return false;
    }
    HGDIOBJ old = SelectObject(mem, dib);
    {
        Bitmap canvas(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)bits);
        Graphics g(&canvas);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.ScaleTransform(g_badgeDpi / 96.0f, g_badgeDpi / 96.0f);
        g.Clear(Color(0, 0, 0, 0));
        draw(g);
    }
    BLENDFUNCTION bf{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    POINT src{ 0, 0 };
    SIZE size{ w, h };
    BOOL ok = UpdateLayeredWindow(hwnd, screen, nullptr, &size, mem, &src, 0, &bf, ULW_ALPHA);
    SelectObject(mem, old);
    DeleteObject(dib);
    DeleteDC(mem);
    ReleaseDC(hwnd, screen);
    return ok != FALSE;
}

void BadgePresent(HWND hwnd){
    RECT rc{};
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;
    bool day = !g_dark;
    bool dark = TaskbarIsDark();
    Color c = BadgeAccent();
    bool hovered = g_badgeHovered;
    bool ok = PresentLayered(hwnd, w, h, [&](Graphics& g) {
        float cx = BADGE_WL / 2.f, cy = BADGE_HL / 2.f;
        if (hovered) {
            // 任务栏托盘图标同款悬停选中框：圆角半透明亮块 + 极淡描边
            const float bw = (float)BADGE_WL - 4.f, bh = (float)BADGE_HL - 4.f;
            GraphicsPath shp;
            RoundRect(shp, RectF(3.f, 4.f, bw, bh), 9.f);
            SolidBrush shb(Color(30, 0, 0, 0));
            g.FillPath(&shb, &shp);
            GraphicsPath box;
            RoundRect(box, RectF(2.f, 2.f, bw, bh), 9.f);
            SolidBrush bg(dark ? Color(40, 255, 255, 255) : Color(70, 255, 255, 255));
            g.FillPath(&bg, &box);
            Pen edge(dark ? Color(40, 255, 255, 255) : Color(55, 120, 140, 165), 1.f);
            g.DrawPath(&edge, &box);
        }
        if (day) DrawSun(g, cx, cy, 9.4f, c);
        else     DrawMoon(g, cx, cy, 9.2f, c);
    });
    if (ok) {
        g_badgeDrawnPhase = day ? 1 : 0;
        g_badgeDrawnDark = dark;
    }
}

void BadgeInfoLayout(int* wl, int* hl){
    // 同一字族/字号：GDI+ 的行居中对齐才能让名称与数值落在同一基线上
    Font fn(L"Microsoft YaHei UI", 13.f, FontStyleRegular, UnitPixel);
    Font fv(L"Microsoft YaHei UI", 13.f, FontStyleBold, UnitPixel);
    Bitmap probe(1, 1, PixelFormat32bppPARGB);
    Graphics mg(&probe);
    std::wstring name = BadgeMonitorName();
    wchar_t val[16];
    swprintf(val, 16, L"%d%%", BadgeValue());
    RectF rn{}, rv{};
    mg.MeasureString(name.c_str(), -1, &fn, PointF(0, 0), &rn);
    mg.MeasureString(val, -1, &fv, PointF(0, 0), &rv);
    float nw = std::min(rn.Width, 320.f);        // 超长显示器名在图内省略
    *wl = (int)ceilf(nw + 9.f + rv.Width) + 20;  // 左右各 10px 内边距（读数框）
    *hl = 29;                                    // 上下各 3px
}

void BadgeInfoHide(){
    if (g_badgeInfo) ShowWindow(g_badgeInfo, SW_HIDE);
    g_badgeInfoShown = false;
    g_badgeInfoKey.clear();
}

void BadgeInfoRefresh(){
    if (!g_badgeInfo || !g_badgeShown) return;
    int wl = 0, hl = 0;
    BadgeInfoLayout(&wl, &hl);
    float k = g_badgeDpi / 96.0f;
    int w = (int)ceilf(wl * k), h = (int)ceilf(hl * k);
    int margin = MulDiv(8, g_badgeDpi, 96);

    HMONITOR hm = MonitorFromWindow(g_badge, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hm, &mi)) return;
    RECT mon = mi.rcMonitor;
    int x, y;
    int gap = MulDiv(3, g_badgeDpi, 96);
    if (g_badgeEdge == 1) {              // 顶部任务栏：放在任务栏下方（避免被任务栏压住）
        x = g_badgeRect.right - w;
        y = g_badgeTaskbarRect.bottom + gap;
    } else if (g_badgeEdge == 0) {       // 左侧任务栏：任务栏右侧
        x = g_badgeTaskbarRect.right + gap;
        y = g_badgeRect.top + (g_badgeRect.bottom - g_badgeRect.top - h) / 2;
    } else if (g_badgeEdge == 2) {       // 右侧任务栏：任务栏左侧
        x = g_badgeTaskbarRect.left - w - gap;
        y = g_badgeRect.top + (g_badgeRect.bottom - g_badgeRect.top - h) / 2;
    } else {                             // 底部任务栏：任务栏上方
        x = g_badgeRect.right - w;
        y = g_badgeTaskbarRect.top - h - gap;
    }
    if (x < mon.left + margin) x = mon.left + margin;
    if (x + w > mon.right - margin) x = mon.right - margin - w;
    if (y < mon.top + margin) y = mon.top + margin;
    if (y + h > mon.bottom - margin) y = mon.bottom - margin - h;

    RECT cur{};
    GetWindowRect(g_badgeInfo, &cur);
    bool sizeChanged = cur.right - cur.left != w || cur.bottom - cur.top != h;
    if (sizeChanged || cur.left != x || cur.top != y)
        SetWindowPos(g_badgeInfo, HWND_TOPMOST, x, y, w, h,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);

    std::wstring key = BadgeMonitorName();
    wchar_t val[16];
    swprintf(val, 16, L"%d%%", BadgeValue());
    key += L'\x1f';
    key += val;
    key += TaskbarIsDark() ? L'T' : L't';
    key += g_dark ? L'D' : L'd';
    if (sizeChanged || key != g_badgeInfoKey) {
        g_badgeInfoKey = key;
        InvalidateRect(g_badgeInfo, nullptr, FALSE);
    }
    ShowWindow(g_badgeInfo, SW_SHOWNOACTIVATE);
    g_badgeInfoShown = true;
}

bool BadgeInfoCreate(){
    if (g_badgeInfo) return true;
    g_badgeInfo = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT,
        kBadgeInfoClass, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
    return g_badgeInfo != nullptr;
}

void BadgeInfoShow(){
    if (!g_badgeShown || !BadgeInfoCreate()) return;
    g_badgeInfoShown = true;             // 先置位：Refresh 里才会触发重绘
    BadgeInfoRefresh();
}

void BadgeInfoPresent(HWND hwnd){
    RECT rc{};
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;
    std::wstring name = BadgeMonitorName();
    wchar_t val[16];
    swprintf(val, 16, L"%d%%", BadgeValue());
    Font fn(L"Microsoft YaHei UI", 13.f, FontStyleRegular, UnitPixel);
    Font fv(L"Microsoft YaHei UI", 13.f, FontStyleBold, UnitPixel);
    Bitmap probe(1, 1, PixelFormat32bppPARGB);
    Graphics mg(&probe);
    RectF rn{}, rv{};
    mg.MeasureString(name.c_str(), -1, &fn, PointF(0, 0), &rn);
    mg.MeasureString(val, -1, &fv, PointF(0, 0), &rv);
    float nw = std::min(rn.Width, 320.f);

    PresentLayered(hwnd, w, h, [&](Graphics& g) {
        // 读数选中框：圆角亮/暗块 + 细描边 + 极淡落影，和任务栏托盘悬停框同风格
        float boxW = nw + 9.f + rv.Width + 20.f, boxH = 29.f;
        bool dark = TaskbarIsDark();
        GraphicsPath shp;
        RoundRect(shp, RectF(1.f, 2.f, boxW - 2.f, boxH - 2.f), 10.f);
        SolidBrush shb(Color(35, 0, 0, 0));
        g.FillPath(&shb, &shp);
        GraphicsPath box;
        RoundRect(box, RectF(0.5f, 0.5f, boxW - 1.f, boxH - 1.f), 10.f);
        SolidBrush bg(dark ? Color(160, 34, 46, 62) : Color(155, 250, 252, 255));
        g.FillPath(&bg, &box);
        Pen edge(dark ? Color(70, 100, 120, 150) : Color(75, 150, 168, 190), 1.f);
        g.DrawPath(&edge, &box);

        StringFormat lf;
        lf.SetLineAlignment(StringAlignmentCenter);
        lf.SetFormatFlags(StringFormatFlagsNoWrap);
        lf.SetTrimming(StringTrimmingEllipsisCharacter);
        RectF nr(10.f, 3.f, nw, 23.f);
        RectF vr(10.f + nw + 9.f, 3.f, rv.Width, 23.f);
        SolidBrush nb(BadgeTextColor());
        SolidBrush vb(BadgeAccent());
        g.DrawString(name.c_str(), -1, &fn, nr, &lf, &nb);
        g.DrawString(val, -1, &fv, vr, &lf, &vb);
    });
}

LRESULT CALLBACK BadgeInfoProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp){
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hwnd, &ps);
        EndPaint(hwnd, &ps);
        BadgeInfoPresent(hwnd);
        return 0;
    }
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_NCHITTEST: return HTTRANSPARENT;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK BadgeProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp){
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hwnd, &ps);
        EndPaint(hwnd, &ps);      // ULW：WM_PAINT 只清无效区，内容由 BadgePresent 呈现
        BadgePresent(hwnd);
        return 0;
    }
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return TRUE;
        }
        break;
    case WM_LBUTTONDOWN:          // 点击由低级鼠标钩子统一处理（任务栏可能盖在贴片上面）
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// a 是否被 b 压在下面。GW_HWNDPREV 取的是 Z 序里「上面一个」，从 a 向上找得到 b 就是 b 在上——
// 返回的是「a 在下」，不是「a 在上」。v1.4.3~v1.5.4 这里叫 BadgeAbove，调用点按字面多写了一个 `!`，
// 任务栏压上来时重抬分支恰好永不触发（issue #13）。
bool BadgeBelow(HWND a, HWND b){
    if (!a || !b) return true;
    for (HWND w = GetWindow(a, GW_HWNDPREV); w; w = GetWindow(w, GW_HWNDPREV))
        if (w == b) return true;
    return false;
}

void BadgeInvalidate(){
    if (g_badge) InvalidateRect(g_badge, nullptr, FALSE);
    if (g_badgeInfoShown) BadgeInfoRefresh();
}

// 低级鼠标钩子只在贴片可见期间存在：钩子装着的每一刻，系统里每个鼠标事件（包括移动）都要先切到
// 本线程跑一遍 MouseLL。贴片隐藏（任务栏自动隐藏）或功能关闭时就卸掉——贴片关闭的用户从此完全不装。
// 安装失败时由 BadgeMaintain 的慢循环重试。
void BadgeMouseHookSync(){
    bool want = g_cfgBadge && g_badgeShown;
    if (want && !g_mouseLL) {
        g_mouseLL = SetWindowsHookExW(WH_MOUSE_LL, MouseLL, g_inst, 0);
    } else if (!want && g_mouseLL) {
        UnhookWindowsHookEx(g_mouseLL);
        g_mouseLL = nullptr;
    }
}

void BadgeDestroy(){
    if (g_badgeInfo) { DestroyWindow(g_badgeInfo); g_badgeInfo = nullptr; }
    if (g_badge) { DestroyWindow(g_badge); g_badge = nullptr; }
    g_badgeShown = false;
    BadgeMouseHookSync();
    g_badgeHovered = false;
    g_badgeInfoShown = false;
    g_badgeDrawnPhase = -1;
    g_badgeInfoKey.clear();
    g_badgeRect = RECT{};
    g_badgeTaskbarRect = RECT{};
    g_badgeHoverSince = 0;
    g_badgeLastClick = 0;
}

bool TaskbarRect(RECT* trOut, int* dpiOut, float* visFrac, RECT* monOut){
    HWND shell = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!shell || !IsWindowVisible(shell)) return false;
    RECT tr{};
    if (!GetWindowRect(shell, &tr)) return false;
    HMONITOR hm = MonitorFromWindow(shell, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hm, &mi)) return false;
    RECT vis{};
    if (!IntersectRect(&vis, &tr, &mi.rcMonitor)) return false;
    int tw = tr.right - tr.left, th = tr.bottom - tr.top;
    if (tw <= 0 || th <= 0) return false;
    bool vertical = tw < th;
    int seen = vertical ? (vis.right - vis.left) : (vis.bottom - vis.top);
    int total = vertical ? tw : th;
    if (seen <= 0) return false;
    *visFrac = (float)seen / (float)total;
    int dpi = 96;
    typedef UINT(WINAPI* PFN)(HWND);
    static PFN fn = (PFN)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
    if (fn) {
        UINT d = fn(shell);
        if (d >= 96) dpi = (int)d;
    }
    *trOut = tr;
    *dpiOut = dpi;
    *monOut = mi.rcMonitor;
    return true;
}

bool BadgeCreate(){
    if (g_badge) return true;
    g_badge = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_LAYERED,
        kBadgeClass, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
    if (!g_badge) return false;
    g_badgeDrawnPhase = -1;
    return true;
}

void BadgeHideNow(){
    g_badgeHoverSince = 0;
    g_badgeHovered = false;
    g_badgeLastClick = 0;
    BadgeInfoHide();
    if (g_badge && g_badgeShown) {
        ShowWindow(g_badge, SW_HIDE);
        g_badgeShown = false;
        BadgeMouseHookSync();
    }
}

void BadgeMaintain(){
    if (!g_cfgBadge) { BadgeDestroy(); return; }

    RECT tr{}, mon{};
    int dpi = 96;
    float visFrac = 0.f;
    if (!TaskbarRect(&tr, &dpi, &visFrac, &mon)) {   // 完全收起：贴片一起消失
        BadgeHideNow();
        return;
    }
    if (!BadgeCreate()) return;

    bool redraw = !g_badgeShown || dpi != g_badgeDpi;
    if (dpi != g_badgeDpi) {
        g_badgeDpi = dpi;
        g_badgeDrawnPhase = -1;
        g_badgeInfoKey.clear();
    }

    int bw = MulDiv(BADGE_WL, dpi, 96);
    int bh = MulDiv(BADGE_HL, dpi, 96);
    int gap = MulDiv(10, dpi, 96);
    int trW = tr.right - tr.left, trH = tr.bottom - tr.top;
    bool vertical = trW < trH;
    HWND shell = FindWindowW(L"Shell_TrayWnd", nullptr);
    HWND tn = shell ? FindWindowExW(shell, nullptr, L"TrayNotifyWnd", nullptr) : nullptr;
    RECT nr{};
    bool hasTray = tn && GetWindowRect(tn, &nr);

    int x, y;
    if (!vertical) {                              // 横向任务栏：托盘区左侧
        int anchor = hasTray ? (int)nr.left : tr.right - MulDiv(220, dpi, 96);
        x = anchor - gap - bw;
        y = tr.top + (trH - bh) / 2;
        if (x < tr.left + gap / 2) x = tr.left + gap / 2;
    } else {                                      // 纵向任务栏：托盘区上方
        int anchor = hasTray ? (int)nr.top : tr.bottom - MulDiv(220, dpi, 96);
        y = anchor - gap - bh;
        x = tr.left + (trW - bw) / 2;
        if (y < tr.top + gap / 2) y = tr.top + gap / 2;
    }

    RECT want{ x, y, x + bw, y + bh };
    RECT isect{};
    if (!IntersectRect(&isect, &want, &mon)) {       // 贴片已跟着任务栏滑出屏幕
        BadgeHideNow();
        return;
    }

    RECT cur{};
    GetWindowRect(g_badge, &cur);
    bool moved = cur.left != x || cur.top != y ||
                 cur.right - cur.left != bw || cur.bottom - cur.top != bh;
    bool wasShown = g_badgeShown;
    if (moved) {
        SetWindowPos(g_badge, HWND_TOPMOST, x, y, bw, bh,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
        if (wasShown) g_badgeInfoKey.clear();
    } else if (!g_badgeShown) {
        SetWindowPos(g_badge, HWND_TOPMOST, x, y, bw, bh,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
    g_badgeShown = true;
    if (!wasShown) BadgeMouseHookSync();       // 贴片刚露面：装上点击钩子
    g_badgeRect = want;
    g_badgeTaskbarRect = tr;

    // 任务栏在哪条边：决定悬停读数显示在图标的上/下/左/右
    g_badgeEdge = 3;
    if (tr.top <= mon.top + 2)           g_badgeEdge = 1;
    else if (tr.bottom >= mon.bottom - 2) g_badgeEdge = 3;
    else if (tr.left <= mon.left + 2)     g_badgeEdge = 0;
    else                                  g_badgeEdge = 2;

    // 任务栏被点一下就会被激活、升到贴片上面：把贴片抬回最上。只能用 HWND_TOPMOST——别想成「插到任务栏
    // 上方那个窗口后面」：任务栏上面紧挨着的通常是它自己的 tooltip（被任务栏拥有），hWndInsertAfter 指向它
    // 会返回 ERROR_ACCESS_DENIED，等于没抬。
    if (shell && BadgeBelow(g_badge, shell))
        SetWindowPos(g_badge, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

    // 任务栏开始收起时读数立即消失，避免盖在正在下滑的任务栏上
    if (visFrac < 0.9f && g_badgeInfoShown) BadgeInfoHide();
    if (g_badgeInfoShown && moved) BadgeInfoRefresh();

    DWORD now = GetTickCount();

    // 悬停读数用光标轮询：任务栏在前台时会盖住贴片的命中层，收不到 WM_MOUSEMOVE
    POINT pt{};
    GetCursorPos(&pt);
    bool over = visFrac >= 0.9f && PtInRect(&g_badgeRect, pt);
    if (over != g_badgeHovered) {
        g_badgeHovered = over;
        InvalidateRect(g_badge, nullptr, FALSE);   // 选中框立即出现/消失
    }
    if (over) {
        if (!g_badgeHoverSince) g_badgeHoverSince = now ? now : 1;
        if (!g_badgeInfoShown && now - g_badgeHoverSince >= 220) BadgeInfoShow();
    } else {
        g_badgeHoverSince = 0;
        if (g_badgeInfoShown) BadgeInfoHide();
    }

    if (redraw) InvalidateRect(g_badge, nullptr, FALSE);

    // 慢项（主题/设备名/数值兜底）限频 500ms；亮度变化走 BadgeInvalidate 即时刷新
    if (now - g_badgeSlowTick >= 500) {
        g_badgeSlowTick = now;
        bool dark = TaskbarIsDark();
        bool day = !g_dark;
        if (dark != g_badgeDrawnDark || (day ? 1 : 0) != g_badgeDrawnPhase)
            InvalidateRect(g_badge, nullptr, FALSE);
        if (g_badgeInfoShown) BadgeInfoRefresh();
        BadgeMouseHookSync();                  // 钩子没装上（上一次失败）就在这里补装
    }

    if (g_badgeInfoShown && shell && BadgeBelow(g_badgeInfo, shell))
        SetWindowPos(g_badgeInfo, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

bool BadgeHitTest(POINT pt){
    if (!g_badge || !g_cfgBadge || !g_badgeShown) return false;
    RECT rc{};
    if (!GetWindowRect(g_badge, &rc)) return false;
    return PtInRect(&rc, pt) != FALSE;
}

void BadgeApplyEnabled(){
    if (!g_msg) return;
    if (!g_cfgBadge) {
        BadgeDestroy();
        KillTimer(g_msg, TMR_FAST);
        return;
    }
    SetTimer(g_msg, TMR_FAST, 16, nullptr);    // ~60Hz：任务栏自动隐藏动画每 ~31ms 走一步，贴片按同节奏跟随
    BadgeMaintain();
}

