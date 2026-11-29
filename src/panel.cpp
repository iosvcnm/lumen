// lumen panel — 主面板：窗口基础/命中/呈现/消息处理
#include "lumen.h"

void CardInsetShadow(Graphics& g, int W, int H){
    // 裁剪区内缩 1.2px：Region 是像素级（无抗锯齿），贴边裁会把阴影压到卡片 AA 边缘上，
    // 在圆角处形成阶梯脏边。内缩后阴影止于边缘内侧，最外圈交给描边与 alpha 渐变。
    GraphicsPath edge;
    RoundRect(edge, RectF(1.2f, 1.2f, (float)W - 2.4f, (float)H - 2.4f), 39.f);
    Region rgn(&edge);
    g.SetClip(&rgn);
    BYTE a = g_dark ? 55 : 40;
    LinearGradientBrush t(PointF(0, 0), PointF(0, 14.f), Color(a, 10, 14, 24), Color(0, 10, 14, 24));
    g.FillRectangle(&t, 0.f, 0.f, (float)W, 14.f);
    LinearGradientBrush b(PointF(0, (float)H), PointF(0, (float)H - 14), Color(a, 10, 14, 24), Color(0, 10, 14, 24));
    g.FillRectangle(&b, 0.f, (float)H - 14.f, (float)W, 14.f);
    LinearGradientBrush l(PointF(0, 0), PointF(14, 0), Color(a, 10, 14, 24), Color(0, 10, 14, 24));
    g.FillRectangle(&l, 0.f, 0.f, 14.f, (float)H);
    LinearGradientBrush r(PointF((float)W, 0), PointF((float)W - 14, 0), Color(a, 10, 14, 24), Color(0, 10, 14, 24));
    g.FillRectangle(&r, (float)W - 14.f, 0.f, 14.f, (float)H);
    g.ResetClip();
}

void BindRound(HWND h, int w, int hgt, int rad, float k ){
    int r = (int)(Scale(rad) * k);
    HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, hgt + 1, r, r);
    SetWindowRgn(h, rgn, TRUE);
}

RECT WorkAreaFor(HWND){
    POINT pt{};
    GetCursorPos(&pt);
    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(mon, &mi)) return mi.rcWork;
    RECT r{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0);
    return r;
}

RECT SafeWorkArea(HWND h){
    RECT wa = WorkAreaFor(h);

    POINT pt{};
    GetCursorPos(&pt);
    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO pm{};
    pm.cbSize = sizeof(pm);
    bool primary = GetMonitorInfoW(MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &pm)
                   && mon == MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
    if (!primary) return wa;

    APPBARDATA pos{};
    pos.cbSize = sizeof(pos);
    if (SHAppBarMessage(ABM_GETTASKBARPOS, &pos)) {
        RECT tb = pos.rc;
        int th = (int)(tb.bottom - tb.top);
        int tw = (int)(tb.right - tb.left);
        if (pos.uEdge == ABE_BOTTOM && th > 0 && th < 200)
            wa.bottom = std::min(wa.bottom, tb.top);
        else if (pos.uEdge == ABE_TOP && th > 0 && th < 200)
            wa.top = std::max(wa.top, tb.bottom);
        else if (pos.uEdge == ABE_LEFT && tw > 0 && tw < 300)
            wa.left = std::max(wa.left, tb.right);
        else if (pos.uEdge == ABE_RIGHT && tw > 0 && tw < 300)
            wa.right = std::min(wa.right, tb.left);
    }
    return wa;
}

void ForceForeground(HWND h){
    if (!h) return;
    DWORD fg = GetWindowThreadProcessId(GetForegroundWindow(), nullptr);
    DWORD me = GetCurrentThreadId();
    if (fg && fg != me) AttachThreadInput(me, fg, TRUE);
    SetForegroundWindow(h);
    SetFocus(h);
    if (fg && fg != me) AttachThreadInput(me, fg, FALSE);
}

void PlacePanel(){
    if (!g_hwnd) return;
    RECT wa = SafeWorkArea(g_hwnd);
    int w = (int)(Scale(PANEL_W) * UI_SCALE), h = (int)(Scale(PageH()) * UI_SCALE), m = Scale(11);
    int x, y;
    if (g_moved) {
        // 用户拖过面板：切页时保持左上角，只在越出工作区时收回
        x = g_movedPos.x;
        y = g_movedPos.y;
        if (x + w > wa.right - m) x = wa.right - w - m;
        if (y + h > wa.bottom - m) y = wa.bottom - h - m;
    } else {
        x = wa.right - w - m;
        y = wa.bottom - h - m;
    }
    if (x < wa.left) x = wa.left;
    if (y < wa.top) y = wa.top;
    SetWindowPos(g_hwnd, HWND_TOPMOST, x, y, w, h, SWP_SHOWWINDOW);
    // 分层窗口呈现（PresentPanel），无需 region 裁剪；圆角由 alpha 抗锯齿
    if (g_moved) { g_movedPos.x = x; g_movedPos.y = y; }   // 收回后同步，连续切页不漂移
}

void OnPanelPaint(HWND hwnd){
    PAINTSTRUCT ps;
    BeginPaint(hwnd, &ps);
    EndPaint(hwnd, &ps);      // ULW 模式：WM_PAINT 只负责清无效区，内容由 PresentPanel 呈现
    PresentPanel(hwnd);
}

void PresentPanel(HWND hwnd){
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right, h = rc.bottom;
    if (w <= 0 || h <= 0) return;
    float k = g_dpi / 96.0f * UI_SCALE;
    int Wl = (int)lroundf(w / k), Hl = (int)lroundf(h / k);

    if (!g_presBmp || g_presW != w || g_presH != h) {
        delete g_presBmp; g_presBmp = nullptr;
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;              // top-down 与 GDI+ 行序一致
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        HDC hdcScreen = GetDC(hwnd);
        HDC mem = CreateCompatibleDC(hdcScreen);
        HBITMAP dib = CreateDIBSection(hdcScreen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        ReleaseDC(hwnd, hdcScreen);
        if (!mem || !dib) { if (mem) DeleteDC(mem); if (dib) DeleteObject(dib); return; }
        if (g_presDC) { if (g_presDIB) DeleteObject(g_presDIB); DeleteDC(g_presDC); }
        g_presDC = mem;
        g_presDIB = dib;
        SelectObject(g_presDC, g_presDIB);
        g_presBmp = new Bitmap(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)bits);
        g_presW = w; g_presH = h;
    }
    Graphics g(g_presBmp);
    // 每帧先清空为全透明：保证圆角外沿没有上一帧残留，再叠静态层
    g.Clear(Color(0, 0, 0, 0));
    g.SetSmoothingMode(SmoothingModeHighQuality);
    g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.ScaleTransform(k, k);

    if (g_page == 0) {
        // 静态层离屏预烘焙：背景/底座/轨道槽/旋钮/图标，仅 DPI·主题·尺寸变化时重建
        if (g_baseDirty || !g_baseBmp || g_baseW != w || g_baseH != h ||
            g_baseDark != g_dark || g_baseK != k) {
            delete g_baseBmp;
            // 2× 超采样：重建时放大一倍绘制再降采样一次，得到 2×2 抗锯齿；
            // 每帧仍是 1:1 贴回（若每帧降采样，拖拽 CPU 会翻数倍）。
            Bitmap* hi = new Bitmap(w * 2, h * 2, PixelFormat32bppPARGB);
            {
                Graphics bgr(hi);
                bgr.SetSmoothingMode(SmoothingModeHighQuality);
                bgr.SetPixelOffsetMode(PixelOffsetModeHighQuality);
                bgr.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
                bgr.ScaleTransform(k * 2.f, k * 2.f);
                DrawPanelStatic(bgr, Wl, Hl);
            }
            g_baseBmp = new Bitmap(w, h, PixelFormat32bppPARGB);
            {
                Graphics bg(g_baseBmp);
                bg.SetInterpolationMode(InterpolationModeHighQualityBicubic);
                bg.SetPixelOffsetMode(PixelOffsetModeHighQuality);
                bg.DrawImage(hi, RectF(0.f, 0.f, (REAL)w, (REAL)h));
            }
            delete hi;
            g_baseW = w; g_baseH = h; g_baseK = k; g_baseDark = g_dark;
            g_baseDirty = false;
        }
        // 设备坐标 1:1 贴回，避免二次重采样导致文字与边缘发虚
        GraphicsState bs = g.Save();
        g.ResetTransform();
        g.SetInterpolationMode(InterpolationModeNearestNeighbor);
        g.DrawImage(g_baseBmp, 0, 0, w, h);
        g.Restore(bs);
        DrawPanelDynamic(g, Wl, Hl);             // 动态层：刻度/进度/数值/胶囊/按钮
    } else {
        int cntHl = (g_page == 1) ? SettingsPageH() : 160 + (int)g_mons.size() * 52;
        int cntH = (int)(cntHl * k);

        // 滚动收敛：内容变化（折叠/显示器增减）后越界部分回到可视范围
        int maxS = SubScrollMax();
        if (g_subScroll > maxS) g_subScroll = maxS;
        if (g_subScroll < 0) g_subScroll = 0;

        if (g_pageCacheDirty || g_chromePage != g_page || !g_chromeBmp || g_chromeW != w || g_chromeH != h) {
            delete g_chromeBmp;
            g_chromeBmp = new Bitmap(w, h, PixelFormat32bppPARGB);
            Graphics cg(g_chromeBmp);
            cg.SetSmoothingMode(SmoothingModeAntiAlias);
            cg.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
            cg.ScaleTransform(k, k);
            DrawSubPageCard(cg, Wl, Hl);
            if (g_page == 1) DrawSettingsChrome(cg, Wl, Hl); else DrawCalibChrome(cg, Wl, Hl);
            g_chromeW = w; g_chromeH = h; g_chromePage = g_page;
        }
        if (g_pageCacheDirty || g_cntPage != g_page || !g_cntBmp || g_cntW != w || g_cntH != cntH) {
            delete g_cntBmp;
            g_cntBmp = new Bitmap(w, cntH > 0 ? cntH : 1, PixelFormat32bppPARGB);
            Graphics cn(g_cntBmp);
            cn.SetSmoothingMode(SmoothingModeAntiAlias);
            cn.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
            cn.ScaleTransform(k, k);
            // 内容按逻辑坐标直画（位图 y = 逻辑 y × k），不预平移——滚动偏移全部由 blit 源坐标承担。
            // 之前在平移前 SetClip 的做法会裁掉位图顶部 82px（clip 固定在设备坐标，不随 translate 移动），
            // 导致前两行控件和组标题消失（issue 反馈的"遮挡/选项缺失"）。
            if (g_page == 1) DrawSettingsContent(cn, Wl, Hl); else DrawCalibContent(cn, Wl, Hl);
            g_cntW = w; g_cntH = cntH; g_cntPage = g_page;
            g_pageCacheDirty = false;    // 重建完成：不清零的话每帧都整页重绘，缓存优化失效
        }

        // DrawImage 的目标矩形在缩放后的逻辑坐标系里（合成目标已 ScaleTransform(k)），
        // 用物理像素尺寸会缩小成 k 倍 → 露出下层残留帧。源矩形保持位图像素（UnitPixel）。
        g.DrawImage(g_chromeBmp, RectF(0.f, 0.f, (float)Wl, (float)Hl));
        // content 位图内坐标 = (逻辑Y − sepL) × k；屏幕可见区从逻辑 98 起、状态行上方 44px 止
        float clipTopL = 98.f;
        float clipHl = (float)Hl - clipTopL - 44.f;
        g.SetInterpolationMode(InterpolationModeNearestNeighbor);
        // 源宽度必须是位图物理宽 w：此前误用 Wl（400 逻辑）→ 源 400px 映到目标 344px，
        // 内容层整体多压一次 k（k²），绘制位置比命中区左偏 1/k，控件看着偏左、点击没反应
        g.DrawImage(g_cntBmp, RectF(0.f, clipTopL, (float)Wl, clipHl),
                    RectF(0.f, (clipTopL + g_subScroll) * k, (float)w, clipHl * k), UnitPixel);
        if (g_page == 1) DrawSettingsStatus(g, Wl, Hl);
        DrawScrollbar(g, Wl, Hl, (g_page == 1) ? SettingsPageH() - 56
                                               : 160 + (int)g_mons.size() * 52);
    }

    BLENDFUNCTION bf{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    POINT src{ 0, 0 };
    SIZE size{ w, h };
    HDC hdcScreen = GetDC(hwnd);
    UpdateLayeredWindow(hwnd, hdcScreen, nullptr, &size, g_presDC, &src, 0, &bf, ULW_ALPHA);
    ReleaseDC(hwnd, hdcScreen);
}

void HidePanel(){
    if (!g_hwnd) return;
    g_menuOpen = false;
    g_menuHover = -1;
    if (g_capSlot) StopCapture();
    if (g_pendSlot) {                    // 面板关掉也要把待注册的键落下去
        KillTimer(g_hwnd, TMR_PEND_HOTKEY);
        int slot = g_pendSlot;
        g_pendSlot = 0;
        ApplyHotkey(slot, g_pendMod, g_pendVk);
    }
    DestroyWindow(g_hwnd);
    g_hwnd = nullptr;
    // g_moved 保留：面板位置跨开关记忆（PanelX/PanelY），下次打开仍在原处
}

int TrackHit(int x, int y){
    double dx = x - KNOB_CX, dy = y - KNOB_CY;
    double d = sqrt(dx * dx + dy * dy);
    if (fabs(d - TRACK_R) > 20.0) return -1;
    double deg = atan2(dy, dx) * 180.0 / PI;
    double t = deg + 90.0;
    if (t < 0) t += 360.0;
    double rel = t - 210.0;
    if (rel < 0) rel += 360.0;
    if (rel > 300.0) return -1;
    return (int)lround(rel / 300.0 * 100.0);
}

void DragTo(int x, int y){
    double dx = x - KNOB_CX, dy = y - KNOB_CY;
    if (dx * dx + dy * dy < 9.0) return;
    double deg = atan2(dy, dx) * 180.0 / PI;
    double t = deg + 90.0;
    if (t < 0) t += 360.0;
    double rel = t - 210.0;
    if (rel < 0) rel += 360.0;
    if (rel > 300.0) return;
    int nv = (int)lround(rel / 300.0 * 100.0);
    int delta = nv - g_val;
    delta = std::max(-5, std::min(5, delta));
    if (delta) Post(g_val + delta);
}

int MenuCount(){ return 1 + (int)g_mons.size(); }

RectF MenuBox(int H){
    float h = MENU_PAD * 2 + (MenuCount() + 1) * MENU_ITEM_H;   // 末行：单屏偏移入口
    float bottom = H - 16.f;
    float top = bottom - h;
    if (top < 250.f) top = 250.f;          // 显示器很多时不再往上顶
    return RectF((PANEL_W - MENU_W) / 2.f, top, MENU_W, bottom - top);
}

RectF MenuItemRect(int i, int H){
    RectF box = MenuBox(H);
    return RectF(box.X + 8.f, box.Y + MENU_PAD + i * MENU_ITEM_H,
                 box.Width - 16.f, MENU_ITEM_H);
}

int MenuHit(int x, int y, int H){
    if (!g_menuOpen) return -1;
    if (!InRect(MenuBox(H), x, y)) return -1;
    for (int i = 0; i < MenuCount(); ++i) {
        RectF r = MenuItemRect(i, H);
        if (x >= r.X && x <= r.X + r.Width && y >= r.Y && y <= r.Y + r.Height) return i;
    }
    RectF f = MenuItemRect(MenuCount(), H);
    if (x >= f.X && x <= f.X + f.Width && y >= f.Y && y <= f.Y + f.Height) return MENU_HIT_CALIB;
    return -1;
}

void ApplyMonitorSel(int idx){
    if (idx >= 0 && idx < (int)g_mons.size()) {
        g_sel = idx;
        g_val = g_mons[idx].pct;
        g_cfgSel = g_mons[idx].key;
    } else {
        g_sel = -1;
        int sum = 0, n = 0;
        for (auto& mm : g_mons) if (mm.controllable) { sum += mm.pct; ++n; }
        g_val = n ? sum / n : g_val;
        g_cfgSel = L"ALL";
    }
    RegPutStr(L"SelMonitor", g_cfgSel);
    BadgeInvalidate();              // 贴片数值/悬停设备名跟随当前选择
}

void MatchSavedSelection(){
    g_sel = -1;
    if (g_cfgSel.empty() || g_cfgSel == L"ALL") return;
    for (int i = 0; i < (int)g_mons.size(); ++i) {
        if (g_mons[i].key == g_cfgSel) { g_sel = i; return; }
    }
}

void DrawMonitorMenu(Graphics& g, int /*W*/, int H){
    RectF box = MenuBox(H);

    // 阴影：三层低透明度向外扩散，和面板卡片同风格
    for (int i = 3; i >= 1; --i) {
        GraphicsPath sp;
        RoundRect(sp, RectF(box.X - i, box.Y - i + 3.f, box.Width + i * 2, box.Height + i * 2), 20.f + i);
        SolidBrush sh(Color(14 + i * 6, 0, 0, 0));
        g.FillPath(&sh, &sp);
    }

    GraphicsPath bp;
    RoundRect(bp, box, 22.f);
    SolidBrush bg(g_pal.menuBg);
    g.FillPath(&bg, &bp);
    Pen be(g_pal.pillEdge, 1.f);
    g.DrawPath(&be, &bp);

    SolidBrush tb(g_pal.text);
    SolidBrush sb(g_pal.sub);
    Font fi(L"Microsoft YaHei UI", FS(13.f), FontStyleRegular, UnitPixel);
    Font fb(L"Microsoft YaHei UI", FS(13.f), FontStyleBold, UnitPixel);

    StringFormat lf;
    lf.SetLineAlignment(StringAlignmentCenter);
    lf.SetFormatFlags(StringFormatFlagsNoWrap);
    lf.SetTrimming(StringTrimmingEllipsisCharacter);

    for (int i = 0; i < MenuCount(); ++i) {
        RectF r = MenuItemRect(i, H);
        bool sel = (i == 0) ? (g_sel < 0) : (g_sel == i - 1);

        if (g_menuHover == i) {
            GraphicsPath hp;
            RoundRect(hp, r, 11.f);
            SolidBrush hb(g_pal.menuHover);
            g.FillPath(&hb, &hp);
        }

        std::wstring label;
        if (i == 0) {
            wchar_t b[64];
            swprintf(b, 64, tr(S_ALLMONFMT), (int)g_mons.size());
            label = b;
        } else {
            const Mon& m = g_mons[i - 1];
            label = m.name;
            if (m.wmi)            label += tr(S_BUILTIN);
            else if (m.primary)   label += tr(S_PRIMARY);
            else                  label += tr(S_EXTERNAL);
            if (m.hdr)            label += tr(S_HDR);
            if (!m.controllable)  label += tr(S_NOADJ);
        }

        // 勾选对号
        if (sel) {
            Pen cp(g_pal.progDot, 2.f);
            cp.SetStartCap(LineCapRound);
            cp.SetEndCap(LineCapRound);
            float cx = r.X + 16, cy = r.Y + r.Height / 2;
            g.DrawLine(&cp, cx - 4, cy, cx - 1, cy + 3);
            g.DrawLine(&cp, cx - 1, cy + 3, cx + 4, cy - 4);
        }

        g.DrawString(label.c_str(), -1, sel ? &fb : &fi,
                     RectF(r.X + 32, r.Y, r.Width - 40, r.Height), &lf, sel ? &tb : &sb);
    }

    // 页脚：单屏偏移校准入口（多屏观感不一致时逐屏补偿）
    RectF fr = MenuItemRect(MenuCount(), H);
    if (g_menuHover == MENU_HIT_CALIB) {
        GraphicsPath hp;
        RoundRect(hp, fr, 11.f);
        SolidBrush hb(g_pal.menuHover);
        g.FillPath(&hb, &hp);
    }
    Pen sepf(g_pal.pillEdge, 1.f);
    g.DrawLine(&sepf, fr.X + 14, fr.Y + 1, fr.X + fr.Width - 14, fr.Y + 1);
    g.DrawString(tr(S_OFFPG), -1, &fi,
                 RectF(fr.X + 32, fr.Y, fr.Width - 44, fr.Height), &lf, &sb);
    // 右侧箭头
    float ax = fr.X + fr.Width - 26, ay = fr.Y + fr.Height / 2;
    Pen ap(g_pal.sub, 1.8f);
    ap.SetStartCap(LineCapRound);
    ap.SetEndCap(LineCapRound);
    g.DrawLine(&ap, ax - 3, ay - 4, ax + 2, ay);
    g.DrawLine(&ap, ax + 2, ay, ax - 3, ay + 4);
}

int HitButton(int x, int y){
    for (int i = 0; i < 4; ++i) {
        float cx = PANEL_W / 2.f + (i - 1.5f) * BTN_DX;
        float dx = x - cx, dy = y - BTN_CY;
        if (dx * dx + dy * dy <= (BTN_R + 4) * (BTN_R + 4)) return i + 1;
    }
    if (x >= PANEL_W / 2 - PILL_W / 2 && x <= PANEL_W / 2 + PILL_W / 2 &&
        y >= PILL_Y && y <= PILL_Y + PILL_H) return 0;
    return -1;
}

void OnQuickAction(int idx){
    if (idx == 1) {
        // 跟随系统时切到当前观感的反色；强制浅/深时一键回「跟随系统」
        g_cfgTheme = (g_cfgTheme == 0) ? (g_dark ? 1 : 2) : 0;
        RegPut(L"ThemeMode", g_cfgTheme);
        LoadTheme();
        AddTray();
        ShowOsdMode(g_cfgTheme == 0 ? tr(S_AUTO) : (g_dark ? tr(S_DARK) : tr(S_LIGHT)));
        if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
    } else if (idx == 2) {
        g_cfgAuto = g_cfgAuto ? 0 : 1;
        RegPut(L"AutoBrightness", g_cfgAuto);
        TouchPageCache();                        // 设置页里的自动开关状态跟着变
        if (g_cfgAuto) ApplyAutoBrightness();
        else g_autoEngaged = false;             // 关闭不打断进行中的过渡，让它滑完；仅停止后续调度
        if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
    } else if (idx == 3) {
        g_dragging = false;
        g_menuOpen = false;
        if (GetCapture() == g_hwnd) ReleaseCapture();
        g_page = 1;
        g_subScroll = 0;
        PlacePanel();                        // 页高已固定，仅按记忆位置定位
        if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
    } else if (idx == 4) {
        TurnOffSelectedScreen();             // 关闭选中屏幕（DDC 0xD6 熄屏，任意输入后恢复）
    }
}

LRESULT OnPanelMouseMove(HWND hwnd, LPARAM lp){
    TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
    TrackMouseEvent(&tme);
    float s = g_dpi / 96.0f * UI_SCALE;
    int x = (int)(GET_X_LPARAM(lp) / s), y = (int)(GET_Y_LPARAM(lp) / s);
    if (g_scrollDrag && g_page >= 1) {   // 滚动条拖动：thumb 跟随（capture 期间移出窗口也更新）
        int contentEnd = (g_page == 1) ? SettingsPageH() - 56
                                       : 160 + (int)g_mons.size() * 52;
        g_subScroll = g_scrollTo = ScrollFromDragY(y, contentEnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    if (g_page == 2) return 0;           // 校准页不响应 hover 与轨道交互
    if (g_page == 1) {                   // 设置页：分组标题悬停 + 底部 GitHub 按钮悬停
        int hh = -1;
        int sy = y + g_subScroll;
        RefreshSetLayout();
        for (int gi = 0; gi < 5; ++gi)
            if (InRect(SetHeaderRect(gi), x, sy)) { hh = gi; break; }
        if (hh != g_setHeaderHover) { g_setHeaderHover = hh; InvalidateRect(hwnd, nullptr, FALSE); }
        bool gh = (g_setFold & 8) && InRect(GithubBtnRect(), x, sy);
        if (gh != g_ghHover) {
            g_ghHover = gh;
            TouchPageCache();            // hover 高亮画在内容缓存层，需重建
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    if (g_menuOpen) {
        int hv = MenuHit(x, y, PANEL_H);
        if (hv != g_menuHover) { g_menuHover = hv; InvalidateRect(hwnd, nullptr, FALSE); }
        return 0;
    }
    if (g_dragging) { DragTo(x, y); return 0; }
    int hv = HitButton(x, y);
    if (hv != g_hover) { g_hover = hv; InvalidateRect(hwnd, nullptr, FALSE); }
    return 0;
}

void OnPanelMouseLeave(HWND hwnd){
    if (g_hover != -1) { g_hover = -1; InvalidateRect(hwnd, nullptr, FALSE); }
    if (g_pressIdx != -1) { g_pressIdx = -1; InvalidateRect(hwnd, nullptr, FALSE); }
    if (g_setHeaderHover != -1) { g_setHeaderHover = -1; InvalidateRect(hwnd, nullptr, FALSE); }
    if (g_ghHover) { g_ghHover = false; TouchPageCache(); InvalidateRect(hwnd, nullptr, FALSE); }
}

bool SetGeneralClick(HWND hwnd, int x, int sy){
    if (InRect(SetToggleRect(0), x, sy)) {
        g_cfgStart = g_cfgStart ? 0 : 1;
        ApplyAutostart(g_cfgStart != 0);
        RegPut(L"Autostart", g_cfgStart);
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    if (InRect(SetLangRect(), x, sy)) {          // 语言整行：循环 跟随系统/中文/English
        g_langPref = (g_langPref + 1) % 3;
        RegPut(L"Lang", g_langPref);
        ApplyLang();
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    if (InRect(SetFontMinusRect(), x, sy) || InRect(SetFontPlusRect(), x, sy)) {
        bool fplus = InRect(SetFontPlusRect(), x, sy);
        g_fontPct = fplus ? std::min(110, g_fontPct + 10)   // 120% 时标签会压到数值，上限 110
                          : std::max(90, g_fontPct - 10);
        RegPut(L"FontPct", g_fontPct);
        g_fontScale = g_fontPct / 100.0f;
        TouchPageCache();
        InvalidateBaseCache();
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    if (InRect(SetToggleRect(3), x, sy)) {      // 任务栏数值贴片（可选）
        g_cfgBadge = g_cfgBadge ? 0 : 1;
        RegPut(L"TaskbarBadge", g_cfgBadge);
        BadgeApplyEnabled();
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    return false;
}

bool SetMouseClick(HWND hwnd, int x, int sy){
    if (InRect(SetCalWheelRect(), x, sy)) {  // 校准滚轮图标位置（自托盘迁入）
        DoCalWheel();
        return true;
    }
    if (InRect(SetMouseToggleRect(0), x, sy)) {
        g_wheelTray = g_wheelTray ? 0 : 1;
        RegPut(L"WheelTray", g_wheelTray);
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    if (InRect(SetMouseToggleRect(1), x, sy)) {
        g_wheelPanel = g_wheelPanel ? 0 : 1;
        RegPut(L"WheelPanel", g_wheelPanel);
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    if (InRect(SetMouseToggleRect(2), x, sy)) {
        g_keyBright = g_keyBright ? 0 : 1;
        RegPut(L"KeyBright", g_keyBright);
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    return false;
}

bool SetAdvClick(HWND hwnd, int x, int sy){
    if (InRect(SetAdvToggleRect(0), x, sy)) {
        g_cfgAuto = g_cfgAuto ? 0 : 1;
        RegPut(L"AutoBrightness", g_cfgAuto);
        if (g_cfgAuto) ApplyAutoBrightness();       // 与快捷按钮一致：打开立即生效（5 秒过渡）
        else g_autoEngaged = false;                 // 关闭不打断进行中的过渡
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    for (int i = 2; i <= 3; ++i) {
        bool tminus = InRect(SetTimeMinusRect(i), x, sy);
        bool tplus  = InRect(SetTimePlusRect(i), x, sy);
        bool pminus = InRect(SetPctMinusRect(i), x, sy);
        bool pplus  = InRect(SetPctPlusRect(i), x, sy);
        if (!tminus && !tplus && !pminus && !pplus) continue;
        if (tminus || tplus) {
            if (i == 2) {
                g_cfgStartH = (g_cfgStartH + (tplus ? 1 : 23)) % 24;
                if (g_cfgEndH <= g_cfgStartH) g_cfgEndH = std::min(23, g_cfgStartH + 1);
                RegPut(L"AutoStartH", g_cfgStartH);
                RegPut(L"AutoEndH", g_cfgEndH);
            } else {
                g_cfgEndH = tplus ? std::min(23, g_cfgEndH + 1)
                                  : std::max(g_cfgStartH + 1, g_cfgEndH - 1);
                RegPut(L"AutoEndH", g_cfgEndH);
            }
        } else {
            int v = (i == 2) ? g_dayPct : g_nightPct;
            v = pplus ? std::min(100, v + 5) : std::max(0, v - 5);
            if (i == 2) { g_dayPct = v; RegPut(L"DayPct", v); }
            else        { g_nightPct = v; RegPut(L"NightPct", v); }
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    if (InRect(SetDdcMinus(), x, sy) || InRect(SetDdcPlus(), x, sy)) {
        bool plus = InRect(SetDdcPlus(), x, sy);
        g_cfgDelay = plus ? std::min(200, g_cfgDelay + 5)
                          : std::max(10, g_cfgDelay - 5);
        RegPut(L"DdcDelay", g_cfgDelay);
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    if (InRect(SetStepMinus(), x, sy) || InRect(SetStepPlus(), x, sy)) {
        static const int steps[4] = { 1, 2, 5, 10 };
        int i = 0;
        while (i < 3 && steps[i] != g_step) ++i;
        i = InRect(SetStepPlus(), x, sy) ? std::min(3, i + 1) : std::max(0, i - 1);
        g_step = steps[i];
        RegPut(L"Step", g_step);
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    if (InRect(SetAdvToggleRect(6), x, sy)) {       // 软件调光（自托盘迁入）
        DoGammaToggle();
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    if (InRect(SetCalWLRect(), x, sy)) {         // 标定 HDR 基准亮度（自托盘迁入）
        DoCalWL();
        return true;
    }
    if (InRect(SetAdvToggleRect(8), x, sy)) {       // 精确熄屏（DDC 0xD6）
        g_ddcOff = g_ddcOff ? 0 : 1;
        RegPut(L"DdcScreenOff", g_ddcOff);
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    if (InRect(SetAdvToggleRect(1), x, sy)) {       // 静止自动降暗（紧挨按时调节）
        g_idleDim = g_idleDim ? 0 : 1;
        RegPut(L"IdleDim", g_idleDim);
        if (!g_idleDim && g_idleDimmed) {           // 关掉即恢复基准，不留在暗态
            g_idleDimmed = false;
            if (g_autoRamp) AutoRampStop();
            Post(g_dimBase);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    if (InRect(SetIdleMinMinus(), x, sy) || InRect(SetIdleMinPlus(), x, sy)) {   // 降暗时间 1–60 分
        bool plus = InRect(SetIdleMinPlus(), x, sy);
        g_idleDimMin = plus ? (g_idleDimMin >= 60 ? 1 : g_idleDimMin + 1)
                            : (g_idleDimMin <= 1 ? 60 : g_idleDimMin - 1);
        RegPut(L"IdleDimMin", g_idleDimMin);
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    if (InRect(SetIdlePctMinus(), x, sy) || InRect(SetIdlePctPlus(), x, sy)) {   // 降暗幅度 10–90%，步进 5
        bool plus = InRect(SetIdlePctPlus(), x, sy);
        g_idleDimPct = plus ? (g_idleDimPct >= 90 ? 10 : g_idleDimPct + 5)
                            : (g_idleDimPct <= 10 ? 90 : g_idleDimPct - 5);
        RegPut(L"IdleDimPct", g_idleDimPct);
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    return false;
}

bool SetHotkeyClick(HWND /*hwnd*/, int x, int sy){
    for (int i = 0; i < 3; ++i) {
        if (InRect(SetEditRect(i), x, sy) || InRect(SetKeyRect(i), x, sy)) {
            if (g_capSlot == i + 1) StopCapture();
            else StartCapture(i + 1);
            return true;
        }
    }
    return false;
}

void OnSettingsPageClick(HWND hwnd, int x, int y){
    SetFocus(hwnd);
    TouchPageCache();                    // 任何设置点击都可能改内容（开关/数值/录制态）
    if (InRect(SetBackRect(), x, y)) {
        StopCapture();
        g_menuOpen = false;
        g_page = 0;
        g_subScroll = 0;
        g_setHeaderHover = -1;
        g_ghHover = false;
        PlacePanel();                // 回主面板
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    RefreshSetLayout();
    int sy = y + g_subScroll;    // 内容坐标：随页内滚动平移（返回按钮/状态行固定，用原 y）
    for (int gi = 0; gi < 5; ++gi) {
        if (!InRect(SetHeaderRect(gi), x, sy)) continue;
        g_setFold ^= (1 << gi);      // 折叠/展开分组，状态记忆（页高固定，无需改窗口）
        RegPut(L"SetFold", g_setFold);
        g_setHeaderHover = -1;
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    // 折叠组的行控件不可见，命中也必须一并失效：否则折叠后下移的其他组
    // （如快捷键的「修改」）会撞上折叠组残留在原坐标的隐形开关/按钮
    if ((g_setFold & 1) && SetGeneralClick(hwnd, x, sy)) return;
    if ((g_setFold & 4) && SetMouseClick(hwnd, x, sy)) return;
    if ((g_setFold & 16) && SetAdvClick(hwnd, x, sy)) return;
    if ((g_setFold & 2) && SetHotkeyClick(hwnd, x, sy)) return;
    // 关于组的 GitHub 卡片按钮：展开时点击打开项目主页
    if ((g_setFold & 8) && InRect(GithubBtnRect(), x, sy)) {
        ShellExecuteW(nullptr, L"open", L"https://github.com/iosvcnm/lumen", nullptr, nullptr, SW_SHOWNOACTIVATE);
        g_ghHover = false;
    }
}

LRESULT OnPanelLButtonDown(HWND hwnd, LPARAM lp){
    float s = g_dpi / 96.0f * UI_SCALE;
    int x = (int)(GET_X_LPARAM(lp) / s), y = (int)(GET_Y_LPARAM(lp) / s);

    if (g_menuOpen) {
        int hit = MenuHit(x, y, PANEL_H);
        g_menuOpen = false;
        g_menuHover = -1;
        if (hit == MENU_HIT_CALIB) {
            g_page = 2;                  // 进入单屏偏移校准页
            g_subScroll = 0;
            PlacePanel();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (hit >= 0) ApplyMonitorSel(hit - 1);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    if (g_page >= 1 && x >= PANEL_W - 14 && SubScrollMax() > 0) {   // 滚动条：点按/拖动 thumb 直接跳转（与控件区不重叠）
        int contentEnd = (g_page == 1) ? SettingsPageH() - 56
                                       : 160 + (int)g_mons.size() * 52;
        int ny = ScrollFromDragY(y, contentEnd);
        SetCapture(hwnd);
        g_scrollDrag = true;
        g_scrollAnim = false;
        if (g_msg) KillTimer(g_msg, TMR_SCROLL_ANIM);
        g_scrollTo = g_subScroll = ny;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    if (g_page == 2) {
        SetFocus(hwnd);
        TouchPageCache();                    // 校准点击（±/归零）改内容
        if (InRect(SetBackRect(), x, y)) {
            g_page = 0;
            g_subScroll = 0;
            PlacePanel();                // 回主面板
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        for (int i = 0; i < (int)g_mons.size(); ++i) {
            int sy = y + g_subScroll;
            bool minus = InRect(CalMinusRect(i), x, sy);
            bool plus  = InRect(CalPlusRect(i), x, sy);
            if (!minus && !plus) continue;
            g_mons[i].off = std::max(-25, std::min(25, g_mons[i].off + (plus ? 1 : -1)));
            RegPut((L"Off_" + g_mons[i].key).c_str(), g_mons[i].off);
            if (g_sel == -1) Post(g_val);   // 「全部显示器」下立即按新偏移重写，所见即所得
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (InRect(CalResetRect(), x, y + g_subScroll)) {
            for (auto& m : g_mons) { m.off = 0; RegPut((L"Off_" + m.key).c_str(), 0); }
            if (g_sel == -1) Post(g_val);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        return 0;
    }

    if (g_page == 1) {
        OnSettingsPageClick(hwnd, x, y);
        return 0;
    }

    int hv = HitButton(x, y);
    g_pressIdx = (hv >= 0) ? hv : -1;   // HitButton: 0=胶囊，1..4=第 i 个按钮
    if (hv == 0) {
        g_menuOpen = true;
        g_menuHover = -1;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    if (hv > 0) { InvalidateRect(hwnd, nullptr, FALSE); OnQuickAction(hv); return 0; }
    SetFocus(hwnd);
    int tv = TrackHit(x, y);
    if (tv >= 0) {
        SetCapture(hwnd);
        g_dragging = true;
        Post(tv);
    }
    return 0;
}

LRESULT OnPanelWheel(HWND /*hwnd*/, WPARAM wp){
    if (g_page >= 1) {                   // 子页：滚轮滚动页内内容，每档 ±104 逻辑 px（缓动到位）
        if (!g_scrollDrag) {
            int d = GET_WHEEL_DELTA_WPARAM(wp);
            if (d) {
                int notches = d / WHEEL_DELTA;
                if (!notches) notches = d > 0 ? 1 : -1;   // 高精度滚轮（delta < 120）也走一行
                ScrollTo(g_subScroll - notches * 104);   // 每档 104 逻辑 px（原 52，滚一格太慢）
            }
        }
        return 0;
    }
    if (g_capSlot || g_menuOpen || !g_wheelPanel) return 0;
    int d = GET_WHEEL_DELTA_WPARAM(wp);
    int steps = (d / WHEEL_DELTA) * g_step;
    if (!steps) steps = d > 0 ? 1 : -1;   // 高精度滚轮（delta < 120）
    Post(g_val + steps);
    return 0;
}

LRESULT OnPanelKeyDown(HWND hwnd, WPARAM wp){
    if (g_capSlot) {
        if (wp == VK_ESCAPE) { int slot = g_capSlot; StopCapture(); UnbindHotkey(slot); return 0; } // Esc 解除绑定
        if (wp == VK_CONTROL || wp == VK_MENU || wp == VK_SHIFT ||
            wp == VK_LWIN || wp == VK_RWIN) return 0;
        UINT mod = 0;
        if (GetKeyState(VK_CONTROL) & 0x8000) mod |= MOD_CONTROL;
        if (GetKeyState(VK_MENU) & 0x8000) mod |= MOD_ALT;
        if (GetKeyState(VK_SHIFT) & 0x8000) mod |= MOD_SHIFT;
        if ((GetKeyState(VK_LWIN) & 0x8000) || (GetKeyState(VK_RWIN) & 0x8000)) mod |= MOD_WIN;
        if (!HotkeyValid(mod, (UINT)wp)) {
            g_hkMsg = 2;
            SetTimer(hwnd, TMR_HK_MSG, 2200, nullptr);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        int slot = g_capSlot;
        StopCapture();
        QueueHotkey(slot, mod, (UINT)wp);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    if (wp == VK_ESCAPE) {
        if (g_menuOpen) {
            g_menuOpen = false;
            g_menuHover = -1;
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (g_page >= 1) {
            g_page = 0;                  // 设置页/校准页：Esc 回主面板
            g_subScroll = 0;
            PlacePanel();
            InvalidateRect(hwnd, nullptr, FALSE);
        } else {
            HidePanel();
        }
    }
    return 0;
}

void OnPanelTimer(HWND hwnd, WPARAM wp){
    if (wp == TMR_HK_MSG) { KillTimer(hwnd, TMR_HK_MSG); g_hkMsg = 0; InvalidateRect(hwnd, nullptr, FALSE); }
    if (wp == TMR_PEND_HOTKEY && g_pendSlot) {
        KillTimer(hwnd, TMR_PEND_HOTKEY);
        int slot = g_pendSlot;
        g_pendSlot = 0;
        ApplyHotkey(slot, g_pendMod, g_pendVk);
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

void OnPanelDragEnd(HWND hwnd){
    RECT r{};
    if (GetWindowRect(hwnd, &r)) {   // 用户拖动结束：记住位置，切页与下次打开沿用
        g_moved = true;
        g_movedPos = POINT{ r.left, r.top };
        RegPut(L"PanelX", (DWORD)r.left);
        RegPut(L"PanelY", (DWORD)r.top);
    }
}

LRESULT OnPanelDpiChanged(HWND hwnd, WPARAM wp, LPARAM lp){
    g_dpi = HIWORD(wp);
    TouchPageCache();
    InvalidateBaseCache();               // 主面板静态层随 DPI 重建
    RECT* r = (RECT*)lp;
    SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(hwnd, nullptr, FALSE);   // 分层窗口：内容随 PresentPanel 重呈现，无需 region
    return 0;
}

void OnPanelDisplayChange(){
    g_dispChangeTick = GetTickCount();   // 模式切换窗口：暂停 gamma 写入避开 GDI 挂死
    g_namesDone = false;
    g_mons = Scan();
    ApplyNames(g_mons);
    MatchSavedSelection();
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

LRESULT CALLBACK PanelProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp){
    switch (msg) {
    case WM_CREATE: {
        typedef UINT(WINAPI* PFN)(HWND);
        auto f = (PFN)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
        if (f) { UINT d = f(hwnd); if (d >= 96) g_dpi = (int)d; }
        return 0;
    }
    case WM_ERASEBKGND: return 1;

    case WM_PAINT:
        OnPanelPaint(hwnd);
        return 0;

    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && !g_dragging && !g_menuOpen && !g_capSlot)
            PostMessage(hwnd, WM_AUTOHIDE, 0, 0);
        return 0;

    case WM_AUTOHIDE:
        if (GetTickCount() - g_panelBorn < 600) return 0;
        if (!g_dragging && !g_menuOpen && !g_capSlot && GetForegroundWindow() != hwnd)
            HidePanel();
        return 0;

    case WM_MOUSEMOVE:
        return OnPanelMouseMove(hwnd, lp);

    case WM_MOUSELEAVE:
        OnPanelMouseLeave(hwnd);
        return 0;

    case WM_LBUTTONDOWN:
        return OnPanelLButtonDown(hwnd, lp);

    case WM_LBUTTONUP:
        if (g_pressIdx != -1) { g_pressIdx = -1; InvalidateRect(hwnd, nullptr, FALSE); }
        if (g_scrollDrag) { g_scrollDrag = false; ReleaseCapture(); return 0; }
        if (g_dragging) { g_dragging = false; ReleaseCapture(); }
        return 0;

    case WM_CAPTURECHANGED:
        g_scrollDrag = false;                // capture 被系统收回（如切页/失焦）时结束拖动
        g_pressIdx = -1;
        return 0;

    case WM_MOUSEWHEEL:
        return OnPanelWheel(hwnd, wp);

    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:   // Alt 按住时字母键产生 SYSKEYDOWN：与 KEYDOWN 同路处理，否则 Alt 组合录不进
        return OnPanelKeyDown(hwnd, wp);

    case WM_TIMER:
        OnPanelTimer(hwnd, wp);
        return 0;

    case WM_EXITSIZEMOVE:
        OnPanelDragEnd(hwnd);
        return 0;

    case WM_NCHITTEST: {
        POINT p{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(hwnd, &p);
        if (g_page >= 1 && p.x < (int)(Scale(140) * UI_SCALE) &&
            p.y < (int)(Scale(60) * UI_SCALE)) return HTCLIENT;
        if (p.y < (int)(Scale(52) * UI_SCALE)) return HTCAPTION;
        return HTCLIENT;
    }
    case WM_DPICHANGED:
        return OnPanelDpiChanged(hwnd, wp, lp);

    case WM_DISPLAYCHANGE:
    case WM_POWERBROADCAST:
        OnPanelDisplayChange();
        return TRUE;

    case WM_CLOSE:
        HidePanel();
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

