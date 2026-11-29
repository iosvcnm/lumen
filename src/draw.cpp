// lumen draw — 绘制基础与新拟物绘制辅助
#include "lumen.h"

void RoundRect(GraphicsPath& p, RectF r, float rad){
    float d = rad * 2;
    p.AddArc(r.X, r.Y, d, d, 180, 90);
    p.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
    p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
    p.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
    p.CloseFigure();
}

void DrawSun(Graphics& g, float cx, float cy, float r, Color c){
    SolidBrush b(c);
    g.FillEllipse(&b, cx - r * 0.22f, cy - r * 0.22f, r * 0.44f, r * 0.44f);
    Pen p(c, r * 0.10f);
    p.SetStartCap(LineCapRound);
    p.SetEndCap(LineCapRound);
    for (int i = 0; i < 8; ++i) {
        double a = i * PI / 4.0;
        g.DrawLine(&p,
            cx + (float)cos(a) * r * 0.58f, cy + (float)sin(a) * r * 0.58f,
            cx + (float)cos(a) * r * 0.95f, cy + (float)sin(a) * r * 0.95f);
    }
}

void DrawCleanSun(Graphics& g, float cx, float cy, float r, Color c){
    float coreR = r * 0.42f;
    SolidBrush brush(c);
    g.FillEllipse(&brush, cx - coreR, cy - coreR, coreR * 2.0f, coreR * 2.0f);
    Pen pen(c, std::max(1.5f, r * 0.14f));
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    float innerDist = r * 0.65f;
    float outerDist = r * 0.95f;
    for (int i = 0; i < 8; ++i) {
        float rad = (float)i * (PI / 4.0f);
        float cf = (float)cos(rad), sf = (float)sin(rad);
        g.DrawLine(&pen, cx + innerDist * cf, cy + innerDist * sf,
                          cx + outerDist * cf, cy + outerDist * sf);
    }
}

void DrawMoon(Graphics& g, float cx, float cy, float r, Color c){
    GraphicsPath a, b;
    a.AddEllipse(cx - r * 0.74f, cy - r * 0.74f, r * 1.48f, r * 1.48f);
    b.AddEllipse(cx - r * 0.26f, cy - r * 0.98f, r * 1.38f, r * 1.38f);
    Region reg(&a);
    reg.Exclude(&b);
    SolidBrush br(c);
    g.FillRegion(&br, &reg);

    SolidBrush st(c);
    float sx = cx + r * 0.55f, sy = cy - r * 0.52f, s = r * 0.11f;
    PointF pts[8];
    for (int i = 0; i < 8; ++i) {
        double ang = i * PI / 4.0;
        float rr = (i % 2 == 0) ? s * 2.2f : s * 0.7f;
        pts[i] = PointF(sx + (float)cos(ang) * rr, sy + (float)sin(ang) * rr);
    }
    g.FillPolygon(&st, pts, 8);
}

void DrawDayNight(Graphics& g, float cx, float cy, float r, Color c){
    // 左半太阳、右半月牙
    GraphicsPath sun;
    sun.AddEllipse(cx - r * 0.92f, cy - r * 0.42f, r * 0.84f, r * 0.84f);
    SolidBrush b(c);
    g.FillPath(&b, &sun);
    Pen p(c, r * 0.10f);
    p.SetStartCap(LineCapRound);
    p.SetEndCap(LineCapRound);
    for (int i = 0; i < 4; ++i) {
        double a = PI + i * PI / 6.0;
        g.DrawLine(&p,
            cx + (float)cos(a) * r * 0.62f, cy + (float)sin(a) * r * 0.62f,
            cx + (float)cos(a) * r * 0.95f, cy + (float)sin(a) * r * 0.95f);
    }
    GraphicsPath m1, m2;
    m1.AddEllipse(cx - r * 0.10f, cy - r * 0.46f, r * 0.92f, r * 0.92f);
    m2.AddEllipse(cx + r * 0.24f, cy - r * 0.62f, r * 0.84f, r * 0.84f);
    Region mr(&m1);
    mr.Exclude(&m2);
    g.FillRegion(&b, &mr);
}

void DrawAuto(Graphics& g, float cx, float cy, float r, Color c){
    Pen p(c, r * 0.085f);
    p.SetStartCap(LineCapRound);
    p.SetEndCap(LineCapRound);
    for (int i = 0; i < 8; ++i) {
        double a = i * PI / 4.0 + PI / 8.0;
        g.DrawLine(&p,
            cx + (float)cos(a) * r * 0.86f, cy + (float)sin(a) * r * 0.86f,
            cx + (float)cos(a) * r * 1.0f, cy + (float)sin(a) * r * 1.0f);
    }
    g.DrawEllipse(&p, cx - r * 0.62f, cy - r * 0.62f, r * 1.24f, r * 1.24f);
    Font f(L"Consolas", r * 1.3f, FontStyleBold, UnitPixel);
    StringFormat sf;
    sf.SetAlignment(StringAlignmentCenter);
    sf.SetLineAlignment(StringAlignmentCenter);
    SolidBrush b(c);
    g.DrawString(L"A", -1, &f, RectF(cx - r, cy - r, r * 2, r * 2), &sf, &b);
}

void DrawGear(Graphics& g, float cx, float cy, float r, Color c){
    SolidBrush b(c);
    g.FillEllipse(&b, cx - r * 0.60f, cy - r * 0.60f, r * 1.20f, r * 1.20f);
    for (int i = 0; i < 8; ++i) {
        double a = i * PI / 4.0;
        float tx = cx + (float)cos(a) * r * 0.78f;
        float ty = cy + (float)sin(a) * r * 0.78f;
        g.FillEllipse(&b, tx - r * 0.20f, ty - r * 0.20f, r * 0.40f, r * 0.40f);
    }
    SolidBrush hole(g_dark ? g_pal.bg1 : g_pal.bg2);
    g.FillEllipse(&hole, cx - r * 0.24f, cy - r * 0.24f, r * 0.48f, r * 0.48f);
}

void DrawPower(Graphics& g, float cx, float cy, float r, Color c){
    // 电源符号：去掉顶部一段的圆环 + 顶部竖线
    Pen p(c, r * 0.16f);
    p.SetStartCap(LineCapRound);
    p.SetEndCap(LineCapRound);
    g.DrawArc(&p, cx - r * 0.62f, cy - r * 0.62f, r * 1.24f, r * 1.24f, -50, 280);
    g.DrawLine(&p, cx, cy - r * 1.05f, cx, cy - r * 0.25f);
}

void DrawTracked(Graphics& g, const wchar_t* s, Font& f, Brush& b,
float cx, float y, float track){
    const int n = (int)wcslen(s);
    std::vector<float> w(n, 0.f);
    float total = track * (n - 1);
    for (int i = 0; i < n; ++i) {
        RectF box;
        g.MeasureString(&s[i], 1, &f, PointF(0, 0), &box);
        w[i] = box.Width;
        total += box.Width;
    }
    float x = cx - total / 2.f;
    for (int i = 0; i < n; ++i) {
        g.DrawString(&s[i], 1, &f, PointF(x, y), &b);
        x += w[i] + track;
    }
}

void AddSquirclePath(GraphicsPath& p, RectF r, float radius){
    float x0 = r.X, y0 = r.Y, x1 = r.GetRight(), y1 = r.GetBottom();
    float rad = std::min(radius, std::min(r.Width, r.Height) * 0.5f);
    float c = rad * 0.5523f;
    p.StartFigure();
    p.AddLine(PointF(x0 + rad, y0), PointF(x1 - rad, y0));
    p.AddBezier(PointF(x1 - rad, y0), PointF(x1 - rad + c, y0),
                PointF(x1, y0 + rad - c), PointF(x1, y0 + rad));
    p.AddLine(PointF(x1, y0 + rad), PointF(x1, y1 - rad));
    p.AddBezier(PointF(x1, y1 - rad), PointF(x1, y1 - rad + c),
                PointF(x1 - rad + c, y1), PointF(x1 - rad, y1));
    p.AddLine(PointF(x1 - rad, y1), PointF(x0 + rad, y1));
    p.AddBezier(PointF(x0 + rad, y1), PointF(x0 + rad - c, y1),
                PointF(x0, y1 - rad + c), PointF(x0, y1 - rad));
    p.AddLine(PointF(x0, y1 - rad), PointF(x0, y0 + rad));
    p.AddBezier(PointF(x0, y0 + rad), PointF(x0, y0 + rad - c),
                PointF(x0 + rad - c, y0), PointF(x0 + rad, y0));
    p.CloseFigure();
}

void DrawNeumorphicShadow(Graphics& g, RectF base, float radius,
float dx, float dy, float spread,
Color color, int steps , float core ){
    BYTE baseA = color.GetAlpha();
    for (int i = steps; i >= 1; --i) {
        float t = (float)i / (float)steps;
        float expand = spread * t;
        BYTE a = (BYTE)(baseA * (1.0f - t) * (1.0f - t) * core);
        if (!a) continue;
        RectF r = base;
        r.Offset(dx * t, dy * t);
        r.Inflate(expand, expand);
        GraphicsPath path;
        AddSquirclePath(path, r, radius + expand * 0.5f);
        SolidBrush b(Color(a, color.GetR(), color.GetG(), color.GetB()));
        g.FillPath(&b, &path);
    }
}

void DrawInnerShadowClip(Graphics& g, GraphicsPath& path,
float dx, float dy, float width,
Color color, int steps ){
    Region rgn(&path);
    GraphicsState st = g.Save();
    g.SetClip(&rgn);
    BYTE baseA = color.GetAlpha();
    for (int i = steps; i >= 1; --i) {
        float t = (float)i / (float)steps;
        BYTE a = (BYTE)(baseA * (1.0f - t) * (1.0f - t));
        if (!a) continue;
        GraphicsState s2 = g.Save();
        g.TranslateTransform(dx * t, dy * t);
        Pen pen(Color(a, color.GetR(), color.GetG(), color.GetB()), width * t);
        g.DrawPath(&pen, &path);
        g.Restore(s2);
    }
    g.Restore(st);
}

Color MixC(Color a, Color b, float t){
    return Color((BYTE)(a.GetA() + (b.GetA() - a.GetA()) * t),
                 (BYTE)(a.GetR() + (b.GetR() - a.GetR()) * t),
                 (BYTE)(a.GetG() + (b.GetG() - a.GetG()) * t),
                 (BYTE)(a.GetB() + (b.GetB() - a.GetB()) * t));
}

void DrawFlatDial(Graphics& g){
    // Phase 2 平面化旋钮：开放式 C 型弧轨（底部开口 90°）+ 内圈刻度点阵 + 简洁中心旋钮。
    // 角度约定与 TrackHit/DragTo 同源：屏幕角 a = 135° 起顺时针扫 270°，0% 在左下、100% 在右下。
    // （原 3D 底座 PNG、方形凹槽外框、多层浮雕与雕刻图标已整体移除。）
    {
        Pen trk(g_dark ? Color(255, 0x11, 0x18, 0x22) : Color(255, 0xE4, 0xEA, 0xF2), TRACK_W);
        trk.SetStartCap(LineCapRound);
        trk.SetEndCap(LineCapRound);
        g.DrawArc(&trk, KNOB_CX - TRACK_R, KNOB_CY - TRACK_R, TRACK_R * 2, TRACK_R * 2,
                  DIAL_START_DEG, DIAL_SWEEP_DEG);
    }
    {
        SolidBrush dot(g_neu.dotOff);
        for (int i = 0; i < DIAL_N; ++i) {
            double a = (DIAL_START_DEG + DIAL_SWEEP_DEG * i / (DIAL_N - 1)) * PI / 180.0;
            float x = KNOB_CX + DOT_RING_R * (float)cos(a);
            float y = KNOB_CY + DOT_RING_R * (float)sin(a);
            g.FillEllipse(&dot, x - DOT_R_FLAT, y - DOT_R_FLAT, DOT_R_FLAT * 2, DOT_R_FLAT * 2);
        }
    }
    {
        // 中心旋钮：极轻投影 + 1px 微边框，替代原厚重凸起
        RectF knob(KNOB_CX - FLAT_KNOB_R, KNOB_CY - FLAT_KNOB_R, FLAT_KNOB_R * 2, FLAT_KNOB_R * 2);
        DrawNeumorphicShadow(g, knob, FLAT_KNOB_R, 1.5f, 2.5f, 6.f, g_neu.shadow,
                             5, g_dark ? 0.55f : 0.30f);
        SolidBrush fill(g_dark ? Color(255, 0x27, 0x35, 0x48) : Color(255, 0xFC, 0xFD, 0xFF));
        g.FillEllipse(&fill, knob.X, knob.Y, knob.Width, knob.Height);
        Pen edge(g_dark ? Color(255, 0x3A, 0x48, 0x5C) : g_pal.panelBorder, 1.f);
        g.DrawEllipse(&edge, knob.X, knob.Y, knob.Width, knob.Height);
    }
    // 居中图标：浅色太阳 / 深色月亮（与底部主题按钮约定一致）
    Color ic = g_neu.dotOn;
    if (g_dark) DrawMoon(g, KNOB_CX, KNOB_CY, 23.f, ic);
    else        DrawCleanSun(g, KNOB_CX, KNOB_CY, 23.f, ic);
}

void DrawNeuConvex(Graphics& g, RectF r, float radius,
Color fillA, Color fillB,
float dx, float dy, float spread, bool pressed){
    GraphicsPath p;
    AddSquirclePath(p, r, radius);
    if (!pressed) {
        DrawNeumorphicShadow(g, r, radius, dx, dy, spread, g_neu.shadow, 7);
    }
    LinearGradientBrush b(PointF(r.X, r.Y), PointF(r.GetRight(), r.GetBottom()), fillA, fillB);
    g.FillPath(&b, &p);
    if (pressed) {
        DrawInnerShadowClip(g, p, 1.2f, 1.6f, 6.f, g_neu.shadow, 5);
        DrawInnerShadowClip(g, p, -0.9f, -1.2f, 4.f, g_neu.highlight, 4);
    } else {
        Color hiEdge = g_dark ? MixC(g_neu.highlight, g_neu.bgBase, 0.25f) : g_neu.highlight;
        Color cs[3] = { hiEdge, Color(0, 0, 0, 0), g_neu.shadow };
        REAL pos[3] = { 0.f, 0.5f, 1.f };
        LinearGradientBrush edge(PointF(r.X, r.Y), PointF(r.GetRight(), r.GetBottom()),
                                 hiEdge, g_neu.shadow);
        edge.SetInterpolationColors(cs, pos, 3);
        Pen ep(&edge, 1.2f);
        g.DrawPath(&ep, &p);
        if (g_dark) {
            // 左上微亮描边（渐变自然消失于右下）
            LinearGradientBrush hg(PointF(r.X, r.Y), PointF(r.GetRight(), r.GetBottom()),
                                   Color(0x48, 0x7A, 0x96, 0xB8),
                                   Color(0, 0x7A, 0x96, 0xB8));
            Pen hp(&hg, 1.2f);
            g.DrawPath(&hp, &p);
        }
    }
}

void DrawNeuCircle(Graphics& g, float cx, float cy, float r, bool hot, bool pressed){
    RectF rr(cx - r, cy - r, r * 2, r * 2);
    if (!pressed) {
        if (g_dark) {
            // 深色：(+4,+6) 右下 8px 渐扩软投影，核心 0xCC04070C 平方衰减 → 拉出悬浮厚度
            DrawNeumorphicShadow(g, rr, r, 4.f, 6.f, 8.f,
                                 Color(0xCC, 0x04, 0x07, 0x0C), 9, 1.0f);
        } else {
            // 投影整体下压（dy 增大、spread 收敛）：避免向上溢出压到上方提示文字
            DrawNeumorphicShadow(g, rr, r, 1.6f, hot ? 5.2f : 4.6f, hot ? 8.0f : 6.4f,
                                 g_neu.shadow, 7);
        }
    }
    Color top, bot;
    if (g_dark) {
        // 深色：135° 凸面渐变（左上受光 → 右下背光），替代单色平涂
        top = Color(0xFF, 0x27, 0x35, 0x48);
        bot = Color(0xFF, 0x15, 0x1E, 0x2A);
    } else {
        top = MixC(g_neu.bgBase, g_neu.highlight, hot ? 0.90f : 0.66f);
        bot = MixC(g_neu.bgBase, g_neu.shadow, pressed ? 0.32f : 0.16f);
    }
    LinearGradientBrush b(PointF(cx - r, cy - r), PointF(cx + r, cy + r), top, bot);
    g.FillEllipse(&b, rr.X, rr.Y, rr.Width, rr.Height);
    if (pressed) {
        GraphicsPath p;
        p.AddEllipse(rr.X, rr.Y, rr.Width, rr.Height);
        DrawInnerShadowClip(g, p, 1.4f, 1.8f, 7.f, g_neu.shadow, 5);
        DrawInnerShadowClip(g, p, -1.0f, -1.3f, 5.f, g_neu.highlight, 4);
    } else if (!g_dark) {
        // 浅色：保留原有顶缘高光 / 底缘暗影弧
        Color hc = Color(230, 255, 255, 255);
        hc = Color((BYTE)(hot ? 235 : 195), hc.GetR(), hc.GetG(), hc.GetB());
        Pen hi(hc, hot ? 2.4f : 2.0f);
        g.DrawArc(&hi, rr.X + 1.2f, rr.Y + 1.2f, rr.Width - 2.4f, rr.Height - 2.4f, 148, 124);
        Pen sh(Color(90, g_neu.shadow.GetR(), g_neu.shadow.GetG(), g_neu.shadow.GetB()), 1.6f);
        g.DrawArc(&sh, rr.X + 1.2f, rr.Y + 1.2f, rr.Width - 2.4f, rr.Height - 2.4f, -32, 118);
    }
    if (g_dark && !pressed) {
        // 深色：内缘 1.5px 整圈 135° 渐变高光（左上冷灰蓝 → 右下全透明，无端点）
        RectF ir(rr.X + 1.2f, rr.Y + 1.2f, rr.Width - 2.4f, rr.Height - 2.4f);
        LinearGradientBrush rg(PointF(ir.X, ir.Y), PointF(ir.GetRight(), ir.GetBottom()),
                               Color((BYTE)(hot ? 0x88 : 0x66), 0x86, 0xA4, 0xC8),
                               Color(0, 0, 0, 0));
        Pen rp(&rg, 1.5f);
        g.DrawEllipse(&rp, ir);
    }
}

void DrawPanelStatic(Graphics& g, int W, int H){
    GraphicsPath card;
    RoundRect(card, RectF(0, 0, (float)W, (float)H), 40.f);
    if (g_dark) {
        // 深色：Phase 4 统一平面化，暂保留原渐变底 + 渐变轮廓
        LinearGradientBrush bg(PointF(0, 0), PointF(0.f, (float)H),
                               Color(0xFF, 0x23, 0x30, 0x40),
                               Color(0xFF, 0x17, 0x20, 0x2B));
        g.FillPath(&bg, &card);
        Pen border(g_pal.border, 1.f);
        g.DrawPath(&border, &card);
        // 深色下在暗色桌面易丢失窗口边界：叠一条左上亮→右下暗的 1px 渐变轮廓
        LinearGradientBrush rim(PointF(0, 0), PointF((float)W, (float)H),
                                Color(0x70, 0x90, 0xB0, 0xD4),
                                Color(0x30, 0x5A, 0x74, 0x92));
        Pen rp(&rim, 1.f);
        g.DrawPath(&rp, &card);
    } else {
        // 浅色 Phase 1 平面化：纯平陶瓷白底 + 1px 极浅冷灰细边，无渐变无立体感
        SolidBrush bg(g_pal.panelBg);
        g.FillPath(&bg, &card);
        Pen border(g_pal.panelBorder, 1.f);
        g.DrawPath(&border, &card);
    }
    // Phase 1：四周斜切高光/内阴影（CardInsetShadow）已整体移除

    SolidBrush tb(g_pal.text);
    Font brand(L"Consolas", 18, FontStyleBold, UnitPixel);
    DrawTracked(g, L"lumen", brand, tb, W / 2.f, 26.f, 6.0f);

    // —— Phase 2 平面旋钮：C 型弧轨 → 内圈刻度点阵 → 简洁中心旋钮 ——
    DrawFlatDial(g);
}

void DrawPanelDynamic(Graphics& g, int W, int H){
    StringFormat sf;
    sf.SetAlignment(StringAlignmentCenter);
    sf.SetLineAlignment(StringAlignmentCenter);
    sf.SetFormatFlags(StringFormatFlagsNoWrap);

    SolidBrush tb(g_pal.text);

    // HDR 判定：选中屏优先级最高；「全部显示器」按真实活动路径（HDR 切换瞬间某屏 DDC 读失败也不误判）
    bool hdrNow = false;
    if (g_sel >= 0 && g_sel < (int)g_mons.size()) hdrNow = g_mons[g_sel].hdr;
    else {
        hdrNow = g_hdrAny.load();
        for (auto& mm : g_mons) if (mm.hdr) hdrNow = true;
    }

    // Phase 2：进度弧 + 端点手柄（替代原环境光晕/激活刻度/旋转凹窝指针）。
    // 角度映射与 TrackHit/DragTo 完全一致：a = 135° + 270° × val/100（屏幕角）。
    // 动态层只画这一条弧与一个圆点，静态层（弧轨/点阵/旋钮）零重绘。
    {
        float sweep = DIAL_SWEEP_DEG * g_val / 100.f;
        if (sweep > 0.5f) {
            Pen prog(g_neu.dotOn, TRACK_W);
            prog.SetStartCap(LineCapRound);
            prog.SetEndCap(LineCapRound);
            g.DrawArc(&prog, KNOB_CX - TRACK_R, KNOB_CY - TRACK_R, TRACK_R * 2, TRACK_R * 2,
                      DIAL_START_DEG, sweep);
        }
        double a = (DIAL_START_DEG + DIAL_SWEEP_DEG * g_val / 100.0) * PI / 180.0;
        float hx = KNOB_CX + TRACK_R * (float)cos(a);
        float hy = KNOB_CY + TRACK_R * (float)sin(a);
        SolidBrush hd(g_neu.dotOn);
        g.FillEllipse(&hd, hx - HANDLE_R, hy - HANDLE_R, HANDLE_R * 2, HANDLE_R * 2);
        Pen rim(g_pal.panelBg, 2.f);   // 底色细环：把手柄从弧轨上分离出来
        g.DrawEllipse(&rim, hx - HANDLE_R, hy - HANDLE_R, HANDLE_R * 2, HANDLE_R * 2);
    }

    // 百分比：浅色深蓝 / 深色琥珀（与进度弧同源）
    wchar_t buf[16];
    swprintf(buf, 16, L"%d%%", g_val);
    Font fv(L"Consolas", 42, FontStyleBold, UnitPixel);   // 缩小 4px：与底座下缘留出呼吸，等宽字形拖动不抖
    SolidBrush pb3(g_neu.textPrimary);   // 规范 4.5：浅 #2E435C / 深 #F2BE63
    g.DrawString(buf, -1, &fv, RectF(0, PCT_Y, (float)W, 52), &sf, &pb3);

    // 显示器下拉胶囊：微凸新拟物（hover 提亮、展开/按下转内凹）
    RectF pill(W / 2.f - PILL_W / 2, PILL_Y, PILL_W, PILL_H);
    {
        bool pp = (g_menuOpen || g_pressIdx == 0);
        Color pA = MixC(g_neu.bgBase, g_neu.highlight, pp ? 0.30f : (g_hover == 0 ? 0.85f : 0.70f));
        Color pB = MixC(g_neu.bgBase, g_neu.shadow, pp ? 0.28f : 0.14f);
        DrawNeuConvex(g, pill, PILL_H / 2.f, pA, pB, 2.f, 3.f, 8.f, pp);
    }

    std::wstring full = tr(S_ALLMON);
    if (g_mons.empty()) {
        full = tr(S_NOCTRL);
    } else if (g_sel >= 0 && g_sel < (int)g_mons.size()) {
        full = g_mons[g_sel].name;
    } else {
        wchar_t b[64];
        swprintf(b, 64, tr(S_ALLMONFMT), (int)g_mons.size());
        full = b;
    }
    std::wstring shown = full;
    if (shown.size() > 14) shown = shown.substr(0, 13) + L"…";
    Font fp(L"Microsoft YaHei UI", FS(14.f), FontStyleRegular, UnitPixel);
    g.DrawString(shown.c_str(), -1, &fp,
                 RectF(pill.X, pill.Y, pill.Width - 22, pill.Height), &sf, &tb);

    // 悬停显示完整名称
    if (g_hover == 0 && full.size() > 14) {
        Font ft(L"Microsoft YaHei UI", FS(12.f), FontStyleRegular, UnitPixel);
        RectF box;
        g.MeasureString(full.c_str(), -1, &ft, PointF(0, 0), &box);
        float tw2 = box.Width + 28, th = 30;
        float tx = (W - tw2) / 2, ty = PILL_Y - th - 8;
        GraphicsPath tp;
        RoundRect(tp, RectF(tx, ty, tw2, th), 10.f);
        SolidBrush tbg(g_pal.menuBg);
        g.FillPath(&tbg, &tp);
        Pen te(g_pal.pillEdge, 1.f);
        g.DrawPath(&te, &tp);
        StringFormat tf;
        tf.SetAlignment(StringAlignmentCenter);
        tf.SetLineAlignment(StringAlignmentCenter);
        g.DrawString(full.c_str(), -1, &ft, RectF(tx, ty, tw2, th), &tf, &tb);
    }

    // 下拉箭头
    float ax = pill.GetRight() - 22, ay = pill.Y + PILL_H / 2;
    Pen ap(g_pal.sub, 1.8f);
    ap.SetStartCap(LineCapRound);
    ap.SetEndCap(LineCapRound);
    g.DrawLine(&ap, ax - 4, ay - 2, ax, ay + 2.5f);
    g.DrawLine(&ap, ax, ay + 2.5f, ax + 4, ay - 2);

    // HDR 徽章：胶囊右侧椭圆小牌，当前选中屏处于 Windows HDR 时出现（钛银蓝 / 琥珀辉光）
    if (hdrNow) {
        // HDR 激活 = 微凹按下态（内阴影反转），文字/细边用主题强调色
        RectF chip(pill.GetRight() + 12, PILL_Y + (PILL_H - 26) / 2, 52, 26);
        Color cA = MixC(g_neu.bgBase, g_neu.shadow, 0.26f);
        Color cB = MixC(g_neu.bgBase, g_neu.highlight, 0.22f);
        DrawNeuConvex(g, chip, 13.f, cA, cB, 1.2f, 1.6f, 5.f, true);
        GraphicsPath cp;
        AddSquirclePath(cp, chip, 13.f);
        Pen glow(Color((BYTE)(g_dark ? 125 : 48), g_neu.dotOn.GetR(),
                        g_neu.dotOn.GetG(), g_neu.dotOn.GetB()), g_dark ? 1.6f : 1.2f);
        g.DrawPath(&glow, &cp);
        Font fh2(L"Consolas", FS(12.f), FontStyleBold, UnitPixel);
        SolidBrush ctb(g_neu.dotOn);
        g.DrawString(L"HDR", -1, &fh2, chip, &sf, &ctb);
    }

    // 提示：HDR 激活时显示 Windows 白电平（滑条镜像）与 lumen 调光比例，两数语义分明
    SolidBrush hb(g_dark ? Color(255, 0x8A, 0x9B, 0xB0) : g_neu.textMuted);   // 深色下进一步提亮
    Font fh(L"Microsoft YaHei UI", FS(10.f), FontStyleRegular, UnitPixel);
    if (hdrNow) {
        wchar_t hb2[96];
        ULONG wl = 0;
        if (g_sel >= 0 && g_sel < (int)g_mons.size()) wl = g_mons[g_sel].sdrwl;
        else {
            for (auto& mm : g_mons) if (mm.hdr && mm.sdrwl) { wl = mm.sdrwl; break; }
            if (!wl) wl = g_hdrAnyWl.load();   // 屏被丢弃时仍显示真实白电平，不再显示 0
        }
        // 标定值只作参考刻度：显示「当前白电平 / 标定最大白电平」，不再参与亮度换算
        if (g_wlMax >= 1500)
            swprintf(hb2, 96, L"Windows 白电平 %lu/%d · lumen 调光 %d%%", wl, g_wlMax, g_val);
        else
            swprintf(hb2, 96, L"Windows 白电平 %lu · lumen 调光 %d%%", wl, g_val);
        g.DrawString(hb2, -1, &fh, RectF(0, HINT_Y, (float)W, 16), &sf, &hb);
    } else {
        g.DrawString(tr(S_HINT), -1, &fh, RectF(0, HINT_Y, (float)W, 16), &sf, &hb);
    }

    // 四个圆形快捷按钮：凸起拟物（落影 + 双向倒角），激活项图标琥珀/深蓝
    for (int i = 0; i < 4; ++i) {
        float cx = W / 2.f + (i - 1.5f) * BTN_DX;
        bool hot = (g_hover == i + 1);
        float rr = hot ? BTN_R + 1.5f : BTN_R;

        DrawNeuCircle(g, cx, BTN_CY, rr, hot, g_pressIdx == i + 1);

        // 激活态：夜间/深色生效（月亮）或自动亮度开启 → 主题强调色（深色琥珀金 / 浅色深海蓝）
        bool act = (i == 0) ? g_dark : ((i == 1) ? (g_cfgAuto != 0) : false);
        Color ic = act ? g_neu.dotOn : g_pal.sub;
        if (act && g_dark) {
            // 深色下叠一层径向琥珀光晕，与旋钮点亮刻度呼应
            GraphicsPath gp;
            gp.AddEllipse(cx - 15.f, BTN_CY - 15.f, 30.f, 30.f);
            PathGradientBrush pg(&gp);
            pg.SetCenterColor(Color(78, g_neu.dotOn.GetR(), g_neu.dotOn.GetG(), g_neu.dotOn.GetB()));
            Color gt(0, g_neu.dotOn.GetR(), g_neu.dotOn.GetG(), g_neu.dotOn.GetB());
            int gn = 1;
            pg.SetSurroundColors(&gt, &gn);
            pg.SetFocusScales(0.20f, 0.20f);
            g.FillPath(&pg, &gp);
        }
        if (i == 0) {
            // 浅色=纯太阳，深色=月亮（与参考图一致，取消日月重叠图标）
            if (g_dark) DrawMoon(g, cx, BTN_CY, 11.f, ic);
            else        DrawCleanSun(g, cx, BTN_CY, 11.f, ic);
        }
        else if (i == 1) DrawAuto(g, cx, BTN_CY, 10.f, ic);
        else if (i == 2) DrawGear(g, cx, BTN_CY, 10.5f, ic);
        else DrawPower(g, cx, BTN_CY, 10.5f, ic);
    }

    if (g_fail) {
        SolidBrush rb(g_pal.danger);
        Font fr(L"Microsoft YaHei UI", FS(9.f), FontStyleRegular, UnitPixel);
        g.DrawString(tr(S_FAIL), -1, &fr, RectF(0, (float)H - 18, (float)W, 14), &sf, &rb);
    }

    if (g_menuOpen) DrawMonitorMenu(g, W, H);
}

