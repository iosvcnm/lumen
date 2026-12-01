// lumen settings — 设置页与校准页：几何/绘制/滚动
#include "lumen.h"

void ToggleTrack(Graphics& g, float x, float y, bool on, bool dark){
    GraphicsPath p;
    RoundRect(p, RectF(x, y, 44, 24), 12.f);
    SolidBrush bg(on ? (dark ? Color(255, 232, 192, 122) : Color(255, 120, 150, 190))
                     : (dark ? Color(255, 44, 58, 76) : Color(255, 214, 224, 238)));
    g.FillPath(&bg, &p);
    SolidBrush knob(Color(255, 255, 255, 255));
    float kx = on ? x + 23 : x + 3;
    g.FillEllipse(&knob, kx, y + 3, 18.f, 18.f);
}

void MiniButton(Graphics& g, float x, float y, bool plus){
    SolidBrush bb(g_pal.pill);
    g.FillEllipse(&bb, x, y, 30.f, 30.f);
    Pen pp(g_pal.sub, 1.8f);
    g.DrawLine(&pp, x + 9, y + 15, x + 21, y + 15);
    if (plus) g.DrawLine(&pp, x + 15, y + 9, x + 15, y + 21);
}

void RefreshSetLayout(){
    // 「关于」body 高度 = 卡片上方 8px 呼吸 + GitHub 卡片（两行入口已移除）
    // 视觉顺序：通用(0) / 快捷键(1) / 鼠标与键盘(2) / 亮度与显示(4) / 关于(3)
    // 折叠位语义不变（bit3=关于、bit4=亮度），只改 Y 分配顺序；已保存的 SetFold 全部兼容
    static const float bodyH[5] = { 4 * SET_ROW, 3 * SET_HKROW, 3 * SET_ROW,
                                    8.f + GH_CARD_H, 8 * SET_ROW };
    static const int visOrder[5] = { 0, 1, 2, 4, 3 };   // 视觉位置 → 组 ID
    float y = 104.f;                       // 首组标题（页首分隔线 y=96 下方）
    for (int vp = 0; vp < 5; ++vp) {
        int i = visOrder[vp];
        if (vp > 0) y += 8.f;              // 组间距（容纳上方分隔线）
        g_setLay.hdrY[i] = y;
        y += SET_HH;
        g_setLay.bodyY[i] = y;
        if (g_setFold & (1 << i)) y += bodyH[i];
    }
    // 卡片位于「关于」body 内，标题下方 8px（折叠时不参与绘制）
    g_setLay.ghY = g_setLay.bodyY[3] + 8.f;
    g_setLay.total = y + 56.f;             // body 底 + 状态行(40) + 底边距
}

int SettingsPageH(){ RefreshSetLayout(); return (int)g_setLay.total; }

RectF SetHeaderRect(int i){
    // 高度取 SET_HH（不到 bodyY）：标题带与展开后首行控件之间不留重叠，命中判定优先级是标题在前
    return RectF(SET_L - 8.f, g_setLay.hdrY[i] - 5.f, SET_R - SET_L + 16.f, SET_HH);
}

float SetRowY(int i){ return g_setLay.bodyY[0] + i * SET_ROW; }

float SetHkY(int i){ return g_setLay.bodyY[1] + i * SET_HKROW; }

float SetMouseRowY(int i){ return g_setLay.bodyY[2] + i * SET_ROW; }

float SetAdvRowY(int i){ return g_setLay.bodyY[4] + i * SET_ROW; }

RectF  SetToggleRect(int i){ return RectF(SET_R - 44.f, SetRowY(i) - 4.f, 44.f, 24.f); }

RectF  SetAdvToggleRect(int i){ return RectF(SET_R - 44.f, SetAdvRowY(i) - 4.f, 44.f, 24.f); }
RectF  SetGammaValueRect(){ return RectF(SET_R - 126.f, SetAdvRowY(6) - 5.f, 126.f, 28.f); }

RectF  SetTimeValueRect(int i){ return RectF(96.f,  SetAdvRowY(i+1) - 6.f, 48.f, 28.f); }

RectF  SetTimeMinusRect(int i){ return RectF(146.f, SetAdvRowY(i+1) - 6.f, 30.f, 30.f); }

RectF  SetTimePlusRect(int i){ return RectF(178.f, SetAdvRowY(i+1) - 6.f, 30.f, 30.f); }

RectF  SetPctValueRect(int i){ return RectF(268.f, SetAdvRowY(i+1) - 6.f, 42.f, 28.f); }

RectF  SetPctMinusRect(int i){ return RectF(312.f, SetAdvRowY(i+1) - 6.f, 30.f, 30.f); }

RectF  SetPctPlusRect(int i){ return RectF(344.f, SetAdvRowY(i+1) - 6.f, 30.f, 30.f); }

RectF  SetDdcValue(){ return RectF(114.f, SetAdvRowY(5) - 6.f, 54.f, 28.f); }

RectF  SetDdcMinus(){ return RectF(170.f, SetAdvRowY(5) - 6.f, 30.f, 30.f); }

RectF  SetDdcPlus(){ return RectF(200.f, SetAdvRowY(5) - 6.f, 30.f, 30.f); }

RectF  SetStepValue(){ return RectF(282.f, SetAdvRowY(5) - 6.f, 26.f, 28.f); }

RectF  SetStepMinus(){ return RectF(312.f, SetAdvRowY(5) - 6.f, 30.f, 30.f); }

RectF  SetStepPlus(){ return RectF(344.f, SetAdvRowY(5) - 6.f, 30.f, 30.f); }

RectF  SetIdleMinValue(){ return RectF(96.f, SetAdvRowY(2) - 6.f, 48.f, 28.f); }

RectF  SetIdleMinMinus(){ return RectF(146.f, SetAdvRowY(2) - 6.f, 30.f, 30.f); }

RectF  SetIdleMinPlus(){ return RectF(178.f, SetAdvRowY(2) - 6.f, 30.f, 30.f); }

RectF  SetIdlePctValue(){ return RectF(268.f, SetAdvRowY(2) - 6.f, 42.f, 28.f); }

RectF  SetIdlePctMinus(){ return RectF(312.f, SetAdvRowY(2) - 6.f, 30.f, 30.f); }

RectF  SetIdlePctPlus(){ return RectF(344.f, SetAdvRowY(2) - 6.f, 30.f, 30.f); }

RectF  SetEditRect(int i){ return RectF(SET_R - 72.f, SetHkY(i), 72.f, 30.f); }

RectF  SetKeyRect(int i){ return RectF(96.f, SetHkY(i), 190.f, 30.f); }

RectF  SetBackRect(){ return RectF(16.f, 8.f, 120.f, 44.f); }

RectF  SetMouseToggleRect(int i){ return RectF(SET_R - 44.f, SetMouseRowY(i) - 4.f, 44.f, 24.f); }

RectF  SetLangRect(){ return RectF(SET_L - 8.f, SetRowY(1) - 6.f, SET_R - SET_L + 16.f, 34.f); }

RectF  SetLangValueRect(){ return RectF(SET_R - 130.f, SetRowY(1) - 2.f, 130.f, 28.f); }

RectF  SetFontValueRect(){ return RectF(260.f, SetRowY(2) - 6.f, 50.f, 28.f); }

RectF  SetFontMinusRect(){ return RectF(312.f, SetRowY(2) - 6.f, 30.f, 30.f); }

RectF  SetFontPlusRect(){ return RectF(344.f, SetRowY(2) - 6.f, 30.f, 30.f); }



RectF  GithubCardRect(){ return RectF(SET_L - 8.f, g_setLay.ghY, SET_R - SET_L + 16.f, GH_CARD_H); }

RectF  GithubBtnRect(){ RectF c = GithubCardRect(); return RectF(c.X + (c.Width - GH_BTN_W) / 2, c.Y + 60.f, GH_BTN_W, GH_BTN_H); }

int SubScrollMax(){
    int end = (g_page == 2) ? (160 + (int)g_mons.size() * 52)
                            : SettingsPageH() - 56;
    int maxS = end + 8 - (PANEL_H - 48);
    return maxS > 0 ? maxS : 0;
}

void ScrollTo(int ny){
    int maxS = SubScrollMax();
    if (ny > maxS) ny = maxS;
    if (ny < 0) ny = 0;
    if (ny == g_subScroll) return;
    g_scrollTo = ny;
    if (!g_scrollAnim && g_msg) { g_scrollAnim = true; SetTimer(g_msg, TMR_SCROLL_ANIM, 16, nullptr); }
}

void ScrollAnimTick(){
    if (!g_scrollAnim) return;
    int d = g_scrollTo - g_subScroll;
    if (d == 0) { g_scrollAnim = false; KillTimer(g_msg, TMR_SCROLL_ANIM); return; }
    int step = d / 4;
    if (step == 0) step = (d > 0) ? 1 : -1;
    g_subScroll += step;
    if (g_subScroll == g_scrollTo) { g_scrollAnim = false; KillTimer(g_msg, TMR_SCROLL_ANIM); }
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

void ScrollbarGeom(int contentEnd, float& trackY0, float& viewH, float& thumbH, int& maxS){
    trackY0 = 102.f;
    float trackY1 = (float)PANEL_H - 46.f;
    viewH = trackY1 - trackY0;
    float contentH = (float)contentEnd + 8.f;
    thumbH = viewH * viewH / contentH;
    if (thumbH < 28.f) thumbH = 28.f;
    maxS = SubScrollMax();
}

int ScrollFromDragY(int y, int contentEnd){
    float trackY0, viewH, thumbH; int maxS;
    ScrollbarGeom(contentEnd, trackY0, viewH, thumbH, maxS);
    if (viewH - thumbH <= 0 || maxS <= 0) return 0;
    float rel = ((float)y - trackY0 - thumbH / 2.f) / (viewH - thumbH);
    int ny = (int)(rel * maxS + 0.5f);
    if (ny < 0) ny = 0;
    if (ny > maxS) ny = maxS;
    return ny;
}

void DrawScrollbar(Graphics& g, int W, int /*H*/, int contentEnd){
    float trackY0, viewH, thumbH; int maxS;
    ScrollbarGeom(contentEnd, trackY0, viewH, thumbH, maxS);
    if (maxS <= 0) return;
    float pos = trackY0 + (viewH - thumbH) * (float)g_subScroll / (float)maxS;
    GraphicsPath trk;
    RoundRect(trk, RectF((float)W - 9.f, trackY0, 4.f, viewH), 2.f);
    SolidBrush tb(g_pal.pillEdge);
    g.FillPath(&tb, &trk);
    GraphicsPath th;
    RoundRect(th, RectF((float)W - 9.f, pos, 4.f, thumbH), 2.f);
    SolidBrush hb(g_pal.sub);
    g.FillPath(&hb, &th);
}

bool InRect(const RectF& r, int x, int y){
    return x >= r.X && x <= r.X + r.Width && y >= r.Y && y <= r.Y + r.Height;
}

void DrawChevron(Graphics& g, float cx, float cy, bool open, Color c){
    Pen p(c, 2.f);
    p.SetStartCap(LineCapRound);
    p.SetEndCap(LineCapRound);
    if (open) {
        g.DrawLine(&p, cx - 5.f, cy - 2.f, cx, cy + 3.f);
        g.DrawLine(&p, cx, cy + 3.f, cx + 5.f, cy - 2.f);
    } else {
        g.DrawLine(&p, cx - 2.f, cy - 5.f, cx + 3.f, cy);
        g.DrawLine(&p, cx + 3.f, cy, cx - 2.f, cy + 5.f);
    }
}

void DrawGitHubMark(Graphics& g, float cx, float cy, float r, Color c){
    SolidBrush b(c);
    g.FillEllipse(&b, cx - r, cy - r * 0.82f, r * 2, r * 1.72f);
    PointF le[3] = { {cx - r*0.88f, cy - r*0.45f}, {cx - r*0.52f, cy - r*1.32f}, {cx - r*0.14f, cy - r*0.72f} };
    PointF re[3] = { {cx + r*0.88f, cy - r*0.45f}, {cx + r*0.52f, cy - r*1.32f}, {cx + r*0.14f, cy - r*0.72f} };
    g.FillPolygon(&b, le, 3);
    g.FillPolygon(&b, re, 3);
    Pen p(c, r * 0.30f);
    p.SetStartCap(LineCapRound);
    p.SetEndCap(LineCapRound);
    g.DrawArc(&p, cx + r*0.15f, cy + r*0.18f, r*1.55f, r*1.15f, 250, 105);
}

void DrawGithubCard(Graphics& g){
    RectF card = GithubCardRect();
    GraphicsPath cp;
    RoundRect(cp, card, 11.f);
    SolidBrush cbg(g_pal.menuBg);
    g.FillPath(&cbg, &cp);
    Pen ce(g_pal.pillEdge, 1.f);
    g.DrawPath(&ce, &cp);

    SolidBrush tb(g_pal.text), sb(g_pal.sub);
    Font ft(L"Microsoft YaHei UI", FS(15.f), FontStyleBold, UnitPixel);
    Font fd(L"Microsoft YaHei UI", FS(11.f), FontStyleRegular, UnitPixel);
    DrawGitHubMark(g, card.X + 30, card.Y + 30, 13.f, g_pal.text);
    g.DrawString(tr(S_GHTITLE), -1, &ft, PointF(card.X + 54, card.Y + 13), &tb);
    g.DrawString(tr(S_GHDESC), -1, &fd, PointF(card.X + 54, card.Y + 38), &sb);

    RectF btn = GithubBtnRect();
    GraphicsPath bp;
    RoundRect(bp, btn, btn.Height / 2.f);
    SolidBrush bb(g_ghHover ? g_pal.pillHover : g_pal.pill);
    g.FillPath(&bb, &bp);
    Pen be(g_pal.pillEdge, 1.f);
    g.DrawPath(&be, &bp);

    Font fb(L"Microsoft YaHei UI", FS(13.f), FontStyleBold, UnitPixel);
    RectF tm;
    g.MeasureString(tr(S_GHSTAR), -1, &fb, PointF(0, 0), &tm);
    float markX = btn.X + (btn.Width - (18.f + 6.f + tm.Width)) / 2.f + 9.f;
    DrawGitHubMark(g, markX, btn.Y + btn.Height / 2.f, 8.f, g_pal.text);
    StringFormat cen;
    cen.SetAlignment(StringAlignmentNear);
    cen.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(tr(S_GHSTAR), -1, &fb,
                 RectF(markX + 15.f, btn.Y, btn.Width, btn.Height), &cen, &tb);
}

void DrawSubPageCard(Graphics& g, int W, int H){
    LinearGradientBrush bg(PointF(0, 0), PointF(0, (float)H), g_pal.bg1, g_pal.bg2);
    GraphicsPath card;
    RoundRect(card, RectF(0, 0, (float)W, (float)H), 40.f);
    g.FillPath(&bg, &card);
    Pen border(g_pal.pillEdge, 1.f);
    g.DrawPath(&border, &card);
    CardInsetShadow(g, W, H);
}

void DrawSettingsChrome(Graphics& g, int W, int /*H*/){
    SolidBrush tb(g_pal.text);
    SolidBrush sb(g_pal.sub);
    Font fb(L"Microsoft YaHei UI", FS(14.f), FontStyleRegular, UnitPixel);
    Font ft(L"Microsoft YaHei UI", FS(22.f), FontStyleBold, UnitPixel);
    StringFormat cen;
    cen.SetAlignment(StringAlignmentCenter);
    cen.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(tr(S_BACK), -1, &fb, PointF(28, 18), &sb);
    g.DrawString(tr(S_SETTINGS), -1, &ft, RectF(0, 46, (float)W, 32), &cen, &tb);
    Pen sep(g_pal.pillEdge, 1.f);
    g.DrawLine(&sep, SET_L, 96.f, SET_R, 96.f);
}

void DrawSettingsContent(Graphics& g, int /*W*/, int /*H*/){
    SolidBrush tb(g_pal.text);
    SolidBrush sb(g_pal.sub);
    SolidBrush acc(g_dark ? g_pal.prog : g_pal.progDot);
    Font fl(L"Microsoft YaHei UI", FS(15.f), FontStyleRegular, UnitPixel);
    Font fv(L"Microsoft YaHei UI", FS(15.f), FontStyleBold, UnitPixel);
    Font fs(L"Microsoft YaHei UI", FS(12.f), FontStyleRegular, UnitPixel);
    // 分组标题：折叠时页面只剩这 4 行文字，12px 经 UI_SCALE(0.86) 后仅约 10px、难以阅读。
    // 提到 16px（介于行标签 15px 与页眉 22px 之间）形成清晰层级；标题行高 SET_HH=34px
    // 与命中矩形不变，英文最长 "Mouse & keyboard" 也远窄于 314px 可用宽度，不会截断/换行/溢出。
    Font fsec(L"Microsoft YaHei UI", FS(16.f), FontStyleRegular, UnitPixel);
    StringFormat cen;
    cen.SetAlignment(StringAlignmentCenter);
    cen.SetLineAlignment(StringAlignmentCenter);
    StringFormat rgt;
    rgt.SetAlignment(StringAlignmentFar);
    rgt.SetLineAlignment(StringAlignmentCenter);

    RefreshSetLayout();
    Pen sep(g_pal.pillEdge, 1.f);
    // 分组标题（按视觉位置绘制）：通用 / 全局快捷键 / 鼠标与键盘 / 亮度与显示 / 关于；chevron 指示展开态
    static const int setTitles[5] = { S_GENERAL, S_HOTKEYS, S_MOUSESET, S_ABOUT, S_DISPLAYADV };
    for (int gi = 0; gi < 5; ++gi) {
        if (gi > 0) g.DrawLine(&sep, SET_L, g_setLay.hdrY[gi] - 12.f, SET_R, g_setLay.hdrY[gi] - 12.f);
        if (g_setHeaderHover == gi) {
            GraphicsPath hp;
            RoundRect(hp, SetHeaderRect(gi), 11.f);
            SolidBrush hb(g_pal.menuHover);
            g.FillPath(&hb, &hp);
        }
        g.DrawString(tr(setTitles[gi]), -1, &fsec, PointF(SET_L, g_setLay.hdrY[gi]), &tb);
        DrawChevron(g, SET_R - 12.f, g_setLay.hdrY[gi] + 15.f, (g_setFold & (1 << gi)) != 0, g_pal.sub);
    }

    wchar_t buf[32];
    if (g_setFold & 1) {   // 通用：启动 / 界面
        Font fv12(L"Microsoft YaHei UI", FS(12.f), FontStyleBold, UnitPixel);
        g.DrawString(tr(S_AUTOSTART), -1, &fl, PointF(SET_L, SetRowY(0)), &tb);
        ToggleTrack(g, SetToggleRect(0).X, SetToggleRect(0).Y, g_cfgStart != 0, g_dark);

        // 语言（点击整行循环 跟随系统 → 中文 → English）
        g.DrawString(tr(S_LANG), -1, &fl, PointF(SET_L, SetRowY(1)), &tb);
        const wchar_t* lv = (g_langPref == 0) ? tr(S_FOLL) : (g_langPref == 1) ? L"中文" : L"English";
        g.DrawString(lv, -1, &fv, SetLangValueRect(), &rgt, &tb);

        // 第 7 行：字体大小（90–120%，步进 10%）
        g.DrawString(tr(S_FONTS), -1, &fl, PointF(SET_L, SetRowY(2)), &tb);
        swprintf(buf, 32, L"%d%%", g_fontPct);
        g.DrawString(buf, -1, &fv12, SetFontValueRect(), &rgt, &tb);
        RectF fm = SetFontMinusRect(), fp2 = SetFontPlusRect();
        MiniButton(g, fm.X, fm.Y, false);
        MiniButton(g, fp2.X, fp2.Y, true);

        // 第 11 行：任务栏数值贴片（可选）：无底框日/夜图标（跟随浅/深主题）、悬停名称+数值、滚轮调节、双击开面板
        g.DrawString(tr(S_BADGE), -1, &fl, PointF(SET_L, SetRowY(3)), &tb);
        ToggleTrack(g, SetToggleRect(3).X, SetToggleRect(3).Y, g_cfgBadge != 0, g_dark);
    }

    if (g_setFold & 16) {  // 亮度与显示：自动调度 / 静止降暗 / 设备高级 / HDR
        g.DrawString(tr(S_AUTOBR), -1, &fl, PointF(SET_L, SetAdvRowY(0)), &tb);
        ToggleTrack(g, SetAdvToggleRect(0).X, SetAdvToggleRect(0).Y, g_cfgAuto != 0, g_dark);

        Font fv13(L"Microsoft YaHei UI", FS(13.f), FontStyleBold, UnitPixel);
        Font fv12(L"Microsoft YaHei UI", FS(12.f), FontStyleBold, UnitPixel);   // 双列数值：12px 才放得下 "08:00" 不折行

        // 第 2 行：静止降暗参数——左 降暗时间 / 右 降暗幅度，两列同排
        g.DrawString(tr(S_IDLEDIMT), -1, &fl, PointF(SET_L, SetAdvRowY(2)), &tb);
        g.DrawString(tr(S_IDLEDIMP), -1, &fs, PointF(216.f, SetAdvRowY(2) + 2), &sb);

        swprintf(buf, 32, g_lang == 2 ? L"%d min" : L"%d 分", g_idleDimMin);
        g.DrawString(buf, -1, &fv12, SetIdleMinValue(), &rgt, &tb);
        MiniButton(g, SetIdleMinMinus().X, SetIdleMinMinus().Y, false);
        MiniButton(g, SetIdleMinPlus().X, SetIdleMinPlus().Y, true);

        swprintf(buf, 32, L"%d%%", g_idleDimPct);
        g.DrawString(buf, -1, &fv12, SetIdlePctValue(), &rgt, &tb);
        MiniButton(g, SetIdlePctMinus().X, SetIdlePctMinus().Y, false);
        MiniButton(g, SetIdlePctPlus().X, SetIdlePctPlus().Y, true);

        for (int i = 2; i <= 3; ++i) {
            // 左列：时间；右列：到点后的目标亮度，两列同排
            g.DrawString(i == 2 ? tr(S_STARTH) : tr(S_ENDH), -1, &fl, PointF(SET_L, SetAdvRowY(i+1)), &sb);
            g.DrawString(i == 2 ? tr(S_DAYBR) : tr(S_NIGHTBR), -1, &fs, PointF(216.f, SetAdvRowY(i+1) + 2), &sb);

            swprintf(buf, 32, L"%02d:00", i == 2 ? g_cfgStartH : g_cfgEndH);
            g.DrawString(buf, -1, &fv12, SetTimeValueRect(i), &rgt, &tb);
            MiniButton(g, SetTimeMinusRect(i).X, SetTimeMinusRect(i).Y, false);
            MiniButton(g, SetTimePlusRect(i).X, SetTimePlusRect(i).Y, true);

            swprintf(buf, 32, L"%d%%", i == 2 ? g_dayPct : g_nightPct);
            g.DrawString(buf, -1, &fv12, SetPctValueRect(i), &rgt, &tb);
            MiniButton(g, SetPctMinusRect(i).X, SetPctMinusRect(i).Y, false);
            MiniButton(g, SetPctPlusRect(i).X, SetPctPlusRect(i).Y, true);
        }
        // 第 6 行：左 DDC 间隔 / 右 步长
        g.DrawString(tr(S_DDC), -1, &fl, PointF(SET_L, SetAdvRowY(5)), &tb);
        swprintf(buf, 32, L"%d ms", g_cfgDelay);
        g.DrawString(buf, -1, &fv13, SetDdcValue(), &rgt, &tb);
        RectF dm = SetDdcMinus(), dp = SetDdcPlus();
        MiniButton(g, dm.X, dm.Y, false);
        MiniButton(g, dp.X, dp.Y, true);
        g.DrawString(tr(S_STEP), -1, &fl, PointF(250.f, SetAdvRowY(5)), &tb);
        swprintf(buf, 32, L"%d", g_step);
        g.DrawString(buf, -1, &fv13, SetStepValue(), &rgt, &tb);
        RectF sm = SetStepMinus(), sp = SetStepPlus();
        MiniButton(g, sm.X, sm.Y, false);
        MiniButton(g, sp.X, sp.Y, true);

        // 第 7 行：软件调光（HDR 显示器用，自托盘迁入）
        // 第 7 行：软件调光（值胶囊点击循环：关 → HDR 下自动 → 始终开启；自动态在 HDR 关闭后自动回退）
        g.DrawString(tr(S_GAMMA), -1, &fl, PointF(SET_L, SetAdvRowY(6)), &tb);
        {
            RectF vr = SetGammaValueRect();
            GraphicsPath vp;
            RoundRect(vp, vr, 13.f);
            SolidBrush vb(g_pal.pill);
            g.FillPath(&vb, &vp);
            const wchar_t* gv = (g_gammaDim == 0) ? tr(S_GM_OFF)
                              : (g_gammaDim == 2) ? tr(S_GM_AUTO) : tr(S_GM_ALWAYS);
            g.DrawString(gv, -1, &fv13, vr, &cen, &tb);
        }

        // 第 8 行：精确熄屏（DDC 0xD6），默认关——MStar 方案显示器有永久损坏 OSD 的已知固件缺陷
        g.DrawString(tr(S_DDCKILL), -1, &fl, PointF(SET_L, SetAdvRowY(7)), &tb);
        ToggleTrack(g, SetAdvToggleRect(7).X, SetAdvToggleRect(7).Y, g_ddcOff != 0, g_dark);

        // 第 1 行（紧跟按时调节）：静止自动降暗开关
        ToggleTrack(g, SetAdvToggleRect(1).X, SetAdvToggleRect(1).Y, g_idleDim != 0, g_dark);
        g.DrawString(tr(S_IDLEDIM), -1, &fl, PointF(SET_L, SetAdvRowY(1)), &tb);

    }

    if (g_setFold & 2) {   // 全局快捷键
        for (int i = 0; i < 3; ++i) {
            float y = SetHkY(i);
            g.DrawString(i == 0 ? tr(S_UP) : i == 1 ? tr(S_DOWN) : tr(S_SHOWPILL), -1, &fl, PointF(SET_L, y + 6), &tb);

            RectF kr = SetKeyRect(i);
            GraphicsPath kp;
            RoundRect(kp, kr, 15.f);
            SolidBrush kb(g_pal.pill);
            g.FillPath(&kb, &kp);
            Pen kpn(g_pal.pillEdge, 1.f);
            g.DrawPath(&kpn, &kp);

            UINT hm = (i == 0) ? g_hkUpMod : (i == 1) ? g_hkDownMod : g_hkShowMod;
            UINT hv = (i == 0) ? g_hkUpVk  : (i == 1) ? g_hkDownVk  : g_hkShowVk;
            std::wstring txt;
            if (g_capSlot == i + 1) txt = tr(S_BINDHINT);
            else if (hv == 0)       txt = tr(S_UNBOUND);
            else                    txt = HotkeyText(hm, hv);
            SolidBrush unboundBrush(g_pal.sub);
            SolidBrush& tc = (g_capSlot == i + 1) ? acc : (hv == 0 ? unboundBrush : sb);
            Font& kf = (g_capSlot == i + 1) ? fs : fl;
            g.DrawString(txt.c_str(), -1, &kf, kr, &cen, &tc);

            RectF er = SetEditRect(i);
            GraphicsPath ep;
            RoundRect(ep, er, 15.f);
            SolidBrush eb(g_pal.pill);
            g.FillPath(&eb, &ep);
            Pen epn(g_pal.pillEdge, 1.f);
            g.DrawPath(&epn, &ep);
            g.DrawString(g_capSlot == i + 1 ? tr(S_CANCEL) : tr(S_MODIFY), -1, &fs, er, &cen, &tb);
        }
    }

    if (g_setFold & 4) {   // 鼠标与键盘：三个开关（与页首开关同款绘制与命中矩形）+ 校准滚轮图标
        g.DrawString(tr(S_WHEELTRAY), -1, &fl, PointF(SET_L, SetMouseRowY(0)), &tb);
        g.DrawString(tr(S_WHEELPANEL), -1, &fl, PointF(SET_L, SetMouseRowY(1)), &tb);
        ToggleTrack(g, SetMouseToggleRect(0).X, SetMouseToggleRect(0).Y, g_wheelTray != 0, g_dark);
        ToggleTrack(g, SetMouseToggleRect(1).X, SetMouseToggleRect(1).Y, g_wheelPanel != 0, g_dark);
        g.DrawString(tr(S_KEYBRIGHT), -1, &fl, PointF(SET_L, SetMouseRowY(2)), &tb);
        ToggleTrack(g, SetMouseToggleRect(2).X, SetMouseToggleRect(2).Y, g_keyBright != 0, g_dark);
    }

    if (g_setFold & 8) {   // 关于：GitHub 卡片（仅展开时显示，点击按钮打开项目主页）
        DrawGithubCard(g);
    }
}

void DrawSettingsStatus(Graphics& g, int /*W*/, int H){
    SolidBrush sb(g_pal.sub);
    Font fs(L"Microsoft YaHei UI", FS(13.5f), FontStyleRegular, UnitPixel);
    SolidBrush eb(g_pal.danger);
    SolidBrush* msgBrush = &sb;
    const wchar_t* msg = tr(S_SIG);
    if (g_hkMsg == 1) {
        msg = tr(S_OCCUPIED); msgBrush = &eb;
    } else if (g_hkMsg == 2) {
        msg = tr(S_NEEDMOD); msgBrush = &eb;
    } else if (g_capSlot) {
        msg = tr(S_NEEDMOD);
    } else if (g_hookDead) {
        msg = tr(S_HOOKFAIL); msgBrush = &eb;
    }
    g.DrawString(msg, -1, &fs, PointF(SET_L, H - 40.f), msgBrush);
    StringFormat rgt;
    rgt.SetAlignment(StringAlignmentFar);
    wchar_t vb[32];
    swprintf(vb, 32, L"v%ls", APP_VERSION);
    g.DrawString(vb, -1, &fs, RectF(SET_R - 80.f, H - 40.f, 80.f, 16.f), &rgt, &sb);
}

float CalRowY(int i){ return 128.f + i * 52.f; }

RectF  CalMinusRect(int i){ return RectF(236.f, CalRowY(i) - 4.f, 30.f, 30.f); }

RectF  CalPlusRect(int i){ return RectF(344.f, CalRowY(i) - 4.f, 30.f, 30.f); }

RectF  CalResetRect(){ return RectF(SET_L, CalRowY((int)g_mons.size()) + 2.f, 130.f, 30.f); }

void DrawCalibChrome(Graphics& g, int W, int /*H*/){
    SolidBrush tb(g_pal.text);
    SolidBrush sb(g_pal.sub);
    Font ft(L"Microsoft YaHei UI", FS(22.f), FontStyleBold, UnitPixel);
    Font fs(L"Microsoft YaHei UI", FS(12.f), FontStyleRegular, UnitPixel);
    StringFormat cen;
    cen.SetAlignment(StringAlignmentCenter);
    cen.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(tr(S_BACK), -1, &fs, PointF(28, 18), &sb);
    g.DrawString(tr(S_OFFPG), -1, &ft, RectF(0, 46, (float)W, 32), &cen, &tb);
    g.DrawString(tr(S_OFFHINT), -1, &fs, RectF(0, 80, (float)W, 16), &cen, &sb);
    Pen sep(g_pal.pillEdge, 1.f);
    g.DrawLine(&sep, SET_L, 102.f, SET_R, 102.f);
}

void DrawCalibContent(Graphics& g, int /*W*/, int /*H*/){
    SolidBrush tb(g_pal.text);
    SolidBrush sb(g_pal.sub);
    SolidBrush acc(g_dark ? g_pal.prog : g_pal.progDot);
    Font fb(L"Microsoft YaHei UI", FS(14.f), FontStyleRegular, UnitPixel);
    Font fs(L"Microsoft YaHei UI", FS(12.f), FontStyleRegular, UnitPixel);
    Font fv(L"Microsoft YaHei UI", FS(15.f), FontStyleBold, UnitPixel);

    StringFormat lft;
    lft.SetLineAlignment(StringAlignmentCenter);
    lft.SetFormatFlags(StringFormatFlagsNoWrap);
    lft.SetTrimming(StringTrimmingEllipsisCharacter);
    StringFormat rgt;
    rgt.SetAlignment(StringAlignmentFar);
    rgt.SetLineAlignment(StringAlignmentCenter);
    StringFormat cen;
    cen.SetAlignment(StringAlignmentCenter);
    cen.SetLineAlignment(StringAlignmentCenter);
    Pen border(g_pal.pillEdge, 1.f);

    for (int i = 0; i < (int)g_mons.size(); ++i) {
        float y = CalRowY(i);
        std::wstring name = g_mons[i].name;
        if (name.size() > 14) name = name.substr(0, 13) + L"…";
        RectF nr(SET_L, y - 4.f, 192.f, 30.f);
        g.DrawString(name.c_str(), -1, &fb, nr, &lft, &tb);

        MiniButton(g, CalMinusRect(i).X, CalMinusRect(i).Y, false);
        MiniButton(g, CalPlusRect(i).X, CalPlusRect(i).Y, true);

        wchar_t vb[12];
        int off = g_mons[i].off;
        if (off > 0) swprintf(vb, 12, L"+%d", off);
        else swprintf(vb, 12, L"%d", off);
        SolidBrush& vbr = off ? acc : sb;
        g.DrawString(vb, -1, &fv, RectF(274.f, y - 4.f, 50.f, 30.f), &rgt, &vbr);
    }

    GraphicsPath rp;
    RoundRect(rp, CalResetRect(), 15.f);
    SolidBrush rb(g_pal.pill);
    g.FillPath(&rb, &rp);
    g.DrawPath(&border, &rp);
    g.DrawString(tr(S_OFFRESET), -1, &fs, CalResetRect(), &cen, &tb);
}

