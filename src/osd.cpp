// lumen osd — OSD 亮度悬浮条
#include "lumen.h"

void OnOsdPaint(HWND hwnd){
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    Bitmap buf(rc.right, rc.bottom, PixelFormat32bppPARGB);
    Graphics g(&buf);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.ScaleTransform(g_dpi / 96.0f, g_dpi / 96.0f);

    // 投影 + 描边：浅色主题下 OSD 落在亮背景上也要有边界
    // 先整幅铺 OSD 底色，避免窗口 RGN 圆角处露出未绘制的黑底
    SolidBrush osdFill(g_pal.osdBg);
    g.FillRectangle(&osdFill, -2.f, -2.f, 194.f, 66.f);
    for (int i = 3; i >= 1; --i) {
        GraphicsPath sp;
        RoundRect(sp, RectF(2.f - i, 3.f - i + 2.f, 186.f + i * 2, 56.f + i * 2), 18.f + i);
        SolidBrush sh(Color(12 + i * 6, 20, 40, 70));
        g.FillPath(&sh, &sp);
    }
    GraphicsPath p;
    RoundRect(p, RectF(0, 0, 190, 62), 18.f);
    SolidBrush bg(g_pal.osdBg);
    g.FillPath(&bg, &p);
    Pen edge(g_pal.border, 1.f);
    g.DrawPath(&edge, &p);

    Font fsub(L"Microsoft YaHei UI", FS(12.f), FontStyleRegular, UnitPixel);
    SolidBrush sb(g_pal.osdSub);
    if (g_osdMode[0]) {
        Font fm(L"Microsoft YaHei UI", FS(20.f), FontStyleBold, UnitPixel);
        SolidBrush tb(g_pal.osdText);
        StringFormat cen;
        cen.SetAlignment(StringAlignmentCenter);
        cen.SetLineAlignment(StringAlignmentCenter);
        g.DrawString(g_osdMode, -1, &fm, RectF(0, 0, 190, 44), &cen, &tb);
        g.DrawString(tr(S_THEME), -1, &fsub, RectF(0, 40, 190, 22), &cen, &sb);
        Graphics dst(hdc);
        dst.DrawImage(&buf, 0, 0);
        EndPaint(hwnd, &ps);
        return;
    }

    wchar_t buf2[32];
    swprintf(buf2, 32, L"%d%%", g_val);
    Font f(L"Consolas", 26, FontStyleBold, UnitPixel);
    SolidBrush tb(g_pal.osdText);
    StringFormat sf;
    sf.SetAlignment(StringAlignmentNear);
    sf.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(buf2, -1, &f, RectF(20, 0, 90, 62), &sf, &tb);

    g.DrawString(tr(S_BRIGHTNESS), -1, &fsub, RectF(88, 0, 80, 62), &sf, &sb);

    Graphics dst(hdc);
    dst.DrawImage(&buf, 0, 0);
    EndPaint(hwnd, &ps);
}

void ShowOsdNow(){
    if (!g_osd) {
        g_osd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_LAYERED,
            kOsdClass, L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, g_inst, nullptr);
        if (!g_osd) return;
        SetLayeredWindowAttributes(g_osd, 0, 238, LWA_ALPHA);
    }
    RECT wa = SafeWorkArea(g_msg);
    int w = Scale(190), h = Scale(62), m = Scale(11);
    int x, y;
    if (g_osdPos.x >= 0 && g_osdPos.y >= 0) {
        // 拖动记忆的位置，clamp 进当前工作区：拔屏/改分辨率后不会留在外面
        x = std::max((int)wa.left,  std::min((int)g_osdPos.x, (int)wa.right - w));
        y = std::max((int)wa.top,   std::min((int)g_osdPos.y, (int)wa.bottom - h));
    } else {
        x = wa.right - w - m;
        y = wa.top + m;
    }
    if (!g_osdDrag) {                     // 拖动中不重定位、不重设定时器（避免拖到一半被隐藏/复位）
        SetWindowPos(g_osd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
        BindRound(g_osd, w, h, 18);
    }
    ShowWindow(g_osd, SW_SHOWNOACTIVATE);
    InvalidateRect(g_osd, nullptr, FALSE);
    if (!g_osdDrag) SetTimer(g_osd, TMR_OSD_AUTOHIDE, 1400, nullptr);
}

void ShowOsd(){
    g_osdMode[0] = 0;
    ShowOsdNow();
}

void ShowOsdMode(const wchar_t* m){
    wcsncpy(g_osdMode, m, 11);
    g_osdMode[11] = 0;
    ShowOsdNow();
}

