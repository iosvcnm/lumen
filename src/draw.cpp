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

Color MixC(Color a, Color b, float t){
    return Color((BYTE)(a.GetA() + (b.GetA() - a.GetA()) * t),
                 (BYTE)(a.GetR() + (b.GetR() - a.GetR()) * t),
                 (BYTE)(a.GetG() + (b.GetG() - a.GetG()) * t),
                 (BYTE)(a.GetB() + (b.GetB() - a.GetB()) * t));
}

void DrawInnerShadowClip(Graphics& g, GraphicsPath& path,
float dx, float dy, float width,
Color color, int steps){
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

void DrawFlatDial(Graphics& g){
    // Phase 2 平面化旋钮：开放式 C 型弧轨（底部开口 90°）+ 内圈刻度点阵 + 简洁中心旋钮。
    // 角度约定与 TrackHit/DragTo 同源：屏幕角 a = 135° 起顺时针扫 270°，0% 在左下、100% 在右下。
    // （原 3D 底座 PNG、方形凹槽外框、多层浮雕与雕刻图标已整体移除。）
    {
        if (g_dark) {
            // 精修：槽底 #10151D（明显深于面板底色）+ 左上内缘近黑阴影 + 右下冷灰微高光
            // + 外侧右/下边缘 1px 唇边反光 → 0-100% 整条未激活轨道深色下清晰可辨
            Pen well(Color(255, 0x10, 0x15, 0x1D), TRACK_W);
            Pen shd(Color(190, 0x02, 0x04, 0x08), TRACK_W - 2.f);
            Pen hil(Color(60, 0x5E, 0x7A, 0x9E), TRACK_W - 2.4f);
            well.SetStartCap(LineCapRound); well.SetEndCap(LineCapRound);
            shd.SetStartCap(LineCapRound); shd.SetEndCap(LineCapRound);
            hil.SetStartCap(LineCapRound); hil.SetEndCap(LineCapRound);
            g.DrawArc(&well, KNOB_CX - TRACK_R, KNOB_CY - TRACK_R, TRACK_R * 2, TRACK_R * 2,
                      DIAL_START_DEG, DIAL_SWEEP_DEG);
            g.DrawArc(&shd, KNOB_CX - 1.f - TRACK_R, KNOB_CY - 1.f - TRACK_R, TRACK_R * 2, TRACK_R * 2,
                      DIAL_START_DEG, DIAL_SWEEP_DEG);
            g.DrawArc(&hil, KNOB_CX + 1.2f - TRACK_R, KNOB_CY + 1.2f - TRACK_R, TRACK_R * 2, TRACK_R * 2,
                      DIAL_START_DEG, DIAL_SWEEP_DEG);
            // 凹槽唇边反光：只画外缘朝右/朝下的弧段（右侧 270°→405°、底部 135°→180°），
            // 左上外缘按光源规律保持阴影，不做全环
            {
                float orR = TRACK_R + TRACK_W / 2.f;
                Pen lip(Color(56, 140, 165, 200), 1.f);
                g.DrawArc(&lip, KNOB_CX - orR, KNOB_CY - orR, orR * 2, orR * 2, 270.f, 135.f);
                g.DrawArc(&lip, KNOB_CX - orR, KNOB_CY - orR, orR * 2, orR * 2, 135.f, 45.f);
            }
        } else {
            // Step1 浅色内凹滑槽：槽体 + 左上内阴影 + 右下内高光（光来自左上；收边宽度保证不越过槽体轮廓）
            Pen well(Color(255, 0xDD, 0xE5, 0xEF), TRACK_W);
            Pen shd(Color(120, 0x9E, 0xAE, 0xC2), TRACK_W - 2.f);
            Pen hil(Color(170, 255, 255, 255), TRACK_W - 2.4f);
            well.SetStartCap(LineCapRound); well.SetEndCap(LineCapRound);
            shd.SetStartCap(LineCapRound); shd.SetEndCap(LineCapRound);
            hil.SetStartCap(LineCapRound); hil.SetEndCap(LineCapRound);
            g.DrawArc(&well, KNOB_CX - TRACK_R, KNOB_CY - TRACK_R, TRACK_R * 2, TRACK_R * 2,
                      DIAL_START_DEG, DIAL_SWEEP_DEG);
            g.DrawArc(&shd, KNOB_CX - 1.f - TRACK_R, KNOB_CY - 1.f - TRACK_R, TRACK_R * 2, TRACK_R * 2,
                      DIAL_START_DEG, DIAL_SWEEP_DEG);
            g.DrawArc(&hil, KNOB_CX + 1.2f - TRACK_R, KNOB_CY + 1.2f - TRACK_R, TRACK_R * 2, TRACK_R * 2,
                      DIAL_START_DEG, DIAL_SWEEP_DEG);
        }
    }
    {
        // 刻度点阵：深色提亮至 #4F5E75、半径收至 1.8px 提升精致度；浅色维持原值
        SolidBrush dot(g_dark ? Color(255, 0x4F, 0x5E, 0x75) : g_neu.dotOff);
        const float dotR = g_dark ? 1.8f : DOT_R_FLAT;
        for (int i = 0; i < DIAL_N; ++i) {
            double a = (DIAL_START_DEG + DIAL_SWEEP_DEG * i / (DIAL_N - 1)) * PI / 180.0;
            float x = KNOB_CX + DOT_RING_R * (float)cos(a);
            float y = KNOB_CY + DOT_RING_R * (float)sin(a);
            g.FillEllipse(&dot, x - dotR, y - dotR, dotR * 2, dotR * 2);
        }
    }
    {
        if (g_dark) {
            // 精修曜石凸起圆盘：135° 对角渐变（左上受光 #283242 → 右下背光 #19202A）
            // + 深黑扩散投影 + 完整 1.2px 边缘高光环（左上冷灰蓝 0.32 → 右下近黑 0.60 平滑过渡）
            // + 同心微阶梯 + 凹槽压深至 #121720、内环右下 1px 微反光边 + 左缘极克制暖金环境反光
            RectF knob(KNOB_CX - FLAT_KNOB_R, KNOB_CY - FLAT_KNOB_R, FLAT_KNOB_R * 2, FLAT_KNOB_R * 2);
            DrawNeumorphicShadow(g, knob, FLAT_KNOB_R, 3.5f, 5.f, 11.f,
                                 Color(165, 0x00, 0x01, 0x03), 8, 0.85f);
            LinearGradientBrush body(PointF(knob.X, knob.Y), PointF(knob.GetRight(), knob.GetBottom()),
                                     Color(255, 0x28, 0x32, 0x42), Color(255, 0x19, 0x20, 0x2A));
            g.FillEllipse(&body, knob.X, knob.Y, knob.Width, knob.Height);
            LinearGradientBrush ring(PointF(knob.X, knob.Y), PointF(knob.GetRight(), knob.GetBottom()),
                                     Color(82, 165, 190, 225), Color(153, 10, 14, 20));
            Pen ringP(&ring, 1.2f);
            g.DrawEllipse(&ringP, knob.X, knob.Y, knob.Width, knob.Height);
            // 同心微阶梯环（r≈52）
            Pen stepHi(Color(60, 0x5E, 0x7A, 0x9E), 2.f);
            g.DrawArc(&stepHi, KNOB_CX - 52.6f, KNOB_CY - 52.6f, 105.2f, 105.2f, 170.f, 130.f);
            Pen stepSh(Color(90, 0x01, 0x03, 0x07), 2.f);
            g.DrawArc(&stepSh, KNOB_CX - 52.f, KNOB_CY - 52.f, 104.f, 104.f, 350.f, 110.f);
            // 深色浅内凹盘面（r=40）：凹槽压深 #121720 + 内缘左上阴影 / 右下 1px 微反光边
            float dr = 40.f;
            SolidBrush disc(Color(255, 0x12, 0x17, 0x20));
            g.FillEllipse(&disc, KNOB_CX - dr, KNOB_CY - dr, dr * 2, dr * 2);
            Pen dSh(Color(130, 0x01, 0x03, 0x07), 2.4f);
            g.DrawArc(&dSh, KNOB_CX - 0.8f - (dr - 1.4f), KNOB_CY - 0.8f - (dr - 1.4f),
                      (dr - 1.4f) * 2, (dr - 1.4f) * 2, 150.f, 140.f);
            Pen dRef(Color(51, 145, 170, 205), 1.f);
            g.DrawArc(&dRef, KNOB_CX + 0.8f - (dr - 1.6f), KNOB_CY + 0.8f - (dr - 1.6f),
                      (dr - 1.6f) * 2, (dr - 1.6f) * 2, 340.f, 120.f);
            // 左缘暖金环境反光（极克制，rgba(245,185,80,0.12)）
            Pen warm(Color(31, 245, 185, 80), 2.f);
            g.DrawArc(&warm, knob.X + 1.6f, knob.Y + 1.6f, knob.Width - 3.2f, knob.Height - 3.2f,
                      140.f, 80.f);
        } else {
            // Step1 新拟物凸起圆盘：右下扩散投影 + 左上 45° 白高光 + 同心微阶梯 + 浅内凹盘面
            RectF knob(KNOB_CX - FLAT_KNOB_R, KNOB_CY - FLAT_KNOB_R, FLAT_KNOB_R * 2, FLAT_KNOB_R * 2);
            DrawNeumorphicShadow(g, knob, FLAT_KNOB_R, 3.5f, 5.f, 11.f,
                                 Color(125, 0x93, 0xA6, 0xC0), 8, 0.62f);
            SolidBrush fill(Color(255, 0xFC, 0xFD, 0xFF));
            g.FillEllipse(&fill, knob.X, knob.Y, knob.Width, knob.Height);
            // 外缘左上高光弧 / 右下收边微暗弧（体积感，不用 1px 全环）
            Pen hi(Color(210, 255, 255, 255), 2.4f);
            g.DrawArc(&hi, knob.X + 1.2f, knob.Y + 1.2f, knob.Width - 2.4f, knob.Height - 2.4f,
                      170.f, 130.f);
            Pen lo(Color(90, 0xA9, 0xBA, 0xD0), 2.2f);
            g.DrawArc(&lo, knob.X + 0.8f, knob.Y + 0.8f, knob.Width - 1.6f, knob.Height - 1.6f,
                      350.f, 110.f);
            // 同心微阶梯环（r≈52）
            Pen stepHi(Color(120, 255, 255, 255), 2.f);
            g.DrawArc(&stepHi, KNOB_CX - 52.6f, KNOB_CY - 52.6f, 105.2f, 105.2f, 170.f, 130.f);
            Pen stepSh(Color(70, 0xA9, 0xBA, 0xD0), 2.f);
            g.DrawArc(&stepSh, KNOB_CX - 52.f, KNOB_CY - 52.f, 104.f, 104.f, 350.f, 110.f);
            // 浅内凹盘面（r=40）：盘体 + 内缘左上阴影 / 右下高光
            float dr = 40.f;
            SolidBrush disc(g_pal.disc);
            g.FillEllipse(&disc, KNOB_CX - dr, KNOB_CY - dr, dr * 2, dr * 2);
            Pen dSh(Color(120, 0xB4, 0xC4, 0xD8), 2.6f);
            g.DrawArc(&dSh, KNOB_CX - 0.8f - (dr - 1.4f), KNOB_CY - 0.8f - (dr - 1.4f),
                      (dr - 1.4f) * 2, (dr - 1.4f) * 2, 150.f, 140.f);
            Pen dHi(Color(140, 255, 255, 255), 2.f);
            g.DrawArc(&dHi, KNOB_CX + 0.8f - (dr - 1.6f), KNOB_CY + 0.8f - (dr - 1.6f),
                      (dr - 1.6f) * 2, (dr - 1.6f) * 2, 340.f, 120.f);
        }
    }
    // 居中图标：浅色太阳 / 深色月亮（与底部主题按钮约定一致）；深色带暖金环境辉光
    Color ic = g_neu.dotOn;
    if (g_dark) {
        GraphicsPath gl;
        float gr = 48.f;
        gl.AddEllipse(KNOB_CX - gr, KNOB_CY - gr, gr * 2, gr * 2);
        PathGradientBrush pgb(&gl);
        pgb.SetCenterColor(Color(60, g_neu.dotOn.GetR(), g_neu.dotOn.GetG(), g_neu.dotOn.GetB()));
        Color gt(0, g_neu.dotOn.GetR(), g_neu.dotOn.GetG(), g_neu.dotOn.GetB());
        int gn = 1;
        pgb.SetSurroundColors(&gt, &gn);
        pgb.SetFocusScales(0.25f, 0.25f);
        g.FillPath(&pgb, &gl);
        DrawMoon(g, KNOB_CX, KNOB_CY, 23.f, ic);
    } else {
        DrawCleanSun(g, KNOB_CX, KNOB_CY, 23.f, ic);
    }
}

void DrawFlatCircle(Graphics& g, float cx, float cy, float r, bool hot, bool pressed){
    RectF c(cx - r, cy - r, r * 2, r * 2);
    if (g_dark) {
        // Step2 曜石单层微凸圆钮：深黑投影 + 冷灰微高光边 + 竖向微渐变盘面；按下内凹
        if (!pressed)
            DrawNeumorphicShadow(g, c, r, 2.f, 3.f, 7.f, Color(160, 0x00, 0x01, 0x03), 5, 0.9f);
        GraphicsPath cp;
        cp.AddEllipse(c);
        LinearGradientBrush b(PointF(c.X, c.Y), PointF(c.GetRight(), c.GetBottom()),
                              pressed ? Color(255, 0x1A, 0x23, 0x30) :
                              hot     ? Color(255, 0x31, 0x40, 0x55) :
                                       Color(255, 0x2B, 0x39, 0x4D),
                              Color(255, 0x15, 0x1E, 0x2A));
        g.FillEllipse(&b, c.X, c.Y, c.Width, c.Height);
        if (pressed) {
            DrawInnerShadowClip(g, cp, 1.1f, 1.5f, 4.5f, Color(150, 0x01, 0x03, 0x07), 4);
            DrawInnerShadowClip(g, cp, -0.8f, -1.1f, 3.f, Color(45, 0x5E, 0x7A, 0x9E), 3);
        } else {
            Pen hi(Color(hot ? 85 : 60, 0x5E, 0x7A, 0x9E), 1.6f);
            g.DrawArc(&hi, c.X + 1.1f, c.Y + 1.1f, c.Width - 2.2f, c.Height - 2.2f, 170.f, 130.f);
            Pen lo(Color(95, 0x01, 0x03, 0x07), 1.6f);
            g.DrawArc(&lo, c.X + 1.f, c.Y + 1.f, c.Width - 2.f, c.Height - 2.f, 350.f, 110.f);
        }
        return;
    }
    // Step1 浅色单层微凸新拟物圆钮：左上高光微边 + 右下轻柔投影；按下=内凹
    if (!pressed)
        DrawNeumorphicShadow(g, c, r, 2.f, 3.f, 7.f, Color(115, 0x93, 0xA6, 0xC0), 5, 0.58f);
    Color fill = pressed ? Color(255, 0xE4, 0xEA, 0xF2) : Color(255, 0xFF, 0xFF, 0xFF);
    SolidBrush b(fill);
    g.FillEllipse(&b, c.X, c.Y, c.Width, c.Height);
    Pen hi(Color(pressed ? BYTE(90) : (hot ? BYTE(235) : BYTE(205)), 255, 255, 255), 1.6f);
    g.DrawEllipse(&hi, c.X + 1.f, c.Y + 1.f, c.Width - 2.f, c.Height - 2.f);
    if (pressed) {
        Pen inSh(Color(110, 0x9E, 0xAE, 0xC2), 2.f);
        g.DrawArc(&inSh, c.X + 2.8f, c.Y + 2.8f, c.Width - 5.6f, c.Height - 5.6f, 150.f, 130.f);
    }
}

void DrawPanelStatic(Graphics& g, int W, int H){
    GraphicsPath card;
    RoundRect(card, RectF(0, 0, (float)W, (float)H), 40.f);
    // Phase 4：双主题统一平面容器 —— 纯平底色 + 1px 细边（浅色陶瓷白 / 深色曜石墨，色值由色板映射）
    SolidBrush bg(g_pal.panelBg);
    g.FillPath(&bg, &card);
    Pen border(g_pal.panelBorder, 1.f);
    g.DrawPath(&border, &card);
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

    // 精修：暖金进度弧双层绘制（深色）——柔和小暖金光晕垫底 + 高对比暖金渐变主体；
    // 浅色维持单色深蓝灰弧。环境反光已移至静态层旋钮左缘（极克制）。
    // 角度映射与 TrackHit/DragTo 完全一致：a = 135° + 270° × val/100（屏幕角）。
    // 动态层只画这一条弧与一个圆点，静态层（弧轨/点阵/旋钮）零重绘。
    {
        float sweep = DIAL_SWEEP_DEG * g_val / 100.f;
        if (sweep > 0.5f) {
            if (g_dark) {
                Pen halo(Color(66, 245, 178, 70), TRACK_W + 4.f);
                halo.SetStartCap(LineCapRound);
                halo.SetEndCap(LineCapRound);
                g.DrawArc(&halo, KNOB_CX - TRACK_R, KNOB_CY - TRACK_R, TRACK_R * 2, TRACK_R * 2,
                          DIAL_START_DEG, sweep);
                PointF p0(KNOB_CX + TRACK_R * (float)cos(DIAL_START_DEG * PI / 180.0),
                          KNOB_CY + TRACK_R * (float)sin(DIAL_START_DEG * PI / 180.0));
                PointF p1(KNOB_CX + TRACK_R * (float)cos((DIAL_START_DEG + DIAL_SWEEP_DEG) * PI / 180.0),
                          KNOB_CY + TRACK_R * (float)sin((DIAL_START_DEG + DIAL_SWEEP_DEG) * PI / 180.0));
                LinearGradientBrush gold(p0, p1, Color(255, 0xF6, 0xC3, 0x63), Color(255, 0xE5, 0x9D, 0x34));
                Pen body(&gold, TRACK_W);
                body.SetStartCap(LineCapRound);
                body.SetEndCap(LineCapRound);
                g.DrawArc(&body, KNOB_CX - TRACK_R, KNOB_CY - TRACK_R, TRACK_R * 2, TRACK_R * 2,
                          DIAL_START_DEG, sweep);
            } else {
                Pen prog(g_neu.dotOn, TRACK_W);
                prog.SetStartCap(LineCapRound);
                prog.SetEndCap(LineCapRound);
                g.DrawArc(&prog, KNOB_CX - TRACK_R, KNOB_CY - TRACK_R, TRACK_R * 2, TRACK_R * 2,
                          DIAL_START_DEG, sweep);
            }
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
    Font fv(L"Consolas", 40, FontStyleBold, UnitPixel);   // Phase 3：42→40，层级更克制；等宽字形拖动不抖
    SolidBrush pb3(g_neu.textPrimary);   // 规范 4.5：浅 #2E435C / 深 #F2BE63
    g.DrawString(buf, -1, &fv, RectF(0, PCT_Y, (float)W, 52), &sf, &pb3);

    // 显示器下拉胶囊：外平内凸 —— 浅色/深色各自微凸浮起（左上高光边 + 右下软投影，无 1px 实线框）
    RectF pill(W / 2.f - PILL_W / 2, PILL_Y, PILL_W, PILL_H);
    {
        bool pp = (g_menuOpen || g_pressIdx == 0);
        GraphicsPath pp2;
        RoundRect(pp2, pill, PILL_H / 2.f);
        if (g_dark) {
            // Step2 曜石微凸胶囊：深黑软投影 + 冷灰微高光边 + 微渐变盘面；展开/按下转内凹
            if (!pp)
                DrawNeumorphicShadow(g, pill, PILL_H / 2.f, 2.f, 3.f, 7.f,
                                     Color(160, 0x00, 0x01, 0x03), 5, 0.9f);
            LinearGradientBrush pb(PointF(pill.X, pill.Y), PointF(pill.GetRight(), pill.GetBottom()),
                                   pp ? Color(255, 0x1E, 0x28, 0x36)
                                 : (g_hover == 0) ? Color(255, 0x31, 0x40, 0x55)
                                                  : Color(255, 0x2B, 0x39, 0x4D),
                                   Color(255, 0x15, 0x1E, 0x2A));
            g.FillPath(&pb, &pp2);
            if (pp) {
                DrawInnerShadowClip(g, pp2, 1.2f, 1.6f, 5.f, Color(150, 0x01, 0x03, 0x07), 4);
                DrawInnerShadowClip(g, pp2, -0.9f, -1.2f, 3.5f, Color(45, 0x5E, 0x7A, 0x9E), 3);
            } else {
                Pen hi(Color(60, 0x5E, 0x7A, 0x9E), 1.3f);
                g.DrawPath(&hi, &pp2);
            }
        } else {
            Color fill = pp ? Color(255, 0xE6, 0xEC, 0xF4)
                 : (g_hover == 0) ? Color(255, 0xFF, 0xFF, 0xFF)
                                  : Color(255, 0xFC, 0xFD, 0xFF);
            if (!pp)
                DrawNeumorphicShadow(g, pill, PILL_H / 2.f, 2.f, 3.f, 7.f,
                                     Color(110, 0x93, 0xA6, 0xC0), 5, 0.55f);
            SolidBrush pbrush(fill);
            g.FillPath(&pbrush, &pp2);
            Pen pe(Color(185, 255, 255, 255), 1.3f);
            g.DrawPath(&pe, &pp2);
        }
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

    // HDR 徽章：胶囊右侧微凹小牌（浅色内凹：内缘左上阴影/右下高光；深色 Step2 再同步），强调色文字
    if (hdrNow) {
        RectF chip(pill.GetRight() + 12, PILL_Y + (PILL_H - 26) / 2, 52, 26);
        GraphicsPath cp;
        RoundRect(cp, chip, 13.f);
        if (!g_dark) {
            SolidBrush cb(Color(255, 0xE8, 0xED, 0xF5));
            g.FillPath(&cb, &cp);
            Pen dSh(Color(120, 0x9E, 0xAE, 0xC2), 1.6f);
            g.DrawArc(&dSh, chip.X + 1.5f, chip.Y + 1.5f, chip.Width - 3.f, chip.Height - 3.f,
                      145.f, 135.f);
            Pen dHi(Color(130, 255, 255, 255), 1.4f);
            g.DrawArc(&dHi, chip.X + 1.8f, chip.Y + 1.8f, chip.Width - 3.6f, chip.Height - 3.6f,
                      335.f, 115.f);
        } else {
            SolidBrush cb(Color(255, 0x1B, 0x25, 0x31));
            g.FillPath(&cb, &cp);
            Pen dSh(Color(140, 0x01, 0x03, 0x07), 1.8f);
            g.DrawArc(&dSh, chip.X + 1.5f, chip.Y + 1.5f, chip.Width - 3.f, chip.Height - 3.f,
                      145.f, 135.f);
            Pen dHi(Color(45, 0x5E, 0x7A, 0x9E), 1.4f);
            g.DrawArc(&dHi, chip.X + 1.8f, chip.Y + 1.8f, chip.Width - 3.6f, chip.Height - 3.6f,
                      335.f, 115.f);
        }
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

    // 四个圆形快捷按钮：扁平微边框正圆、等距居中，整行左右缘与显示器胶囊对齐；
    // 激活项图标转主题强调色（深色琥珀金 / 浅色深海蓝）
    for (int i = 0; i < 4; ++i) {
        float cx = W / 2.f + (i - 1.5f) * BTN_DX;
        bool hot = (g_hover == i + 1);

        DrawFlatCircle(g, cx, BTN_CY, BTN_R, hot, g_pressIdx == i + 1);

        bool act = (i == 0) ? g_dark : ((i == 1) ? (g_cfgAuto != 0) : false);
        Color ic = act ? g_neu.dotOn : g_pal.sub;
        if (i == 0) {
            // 浅色=纯太阳，深色=月亮（与参考图一致，取消日月重叠图标）
            if (g_dark) DrawMoon(g, cx, BTN_CY, 9.f, ic);
            else        DrawCleanSun(g, cx, BTN_CY, 9.f, ic);
        }
        else if (i == 1) DrawAuto(g, cx, BTN_CY, 8.5f, ic);
        else if (i == 2) DrawGear(g, cx, BTN_CY, 9.f, ic);
        else DrawPower(g, cx, BTN_CY, 9.f, ic);
    }

    if (g_fail) {
        SolidBrush rb(g_pal.danger);
        Font fr(L"Microsoft YaHei UI", FS(9.f), FontStyleRegular, UnitPixel);
        g.DrawString(tr(S_FAIL), -1, &fr, RectF(0, (float)H - 18, (float)W, 14), &sf, &rb);
    }

    if (g_menuOpen) DrawMonitorMenu(g, W, H);
}

