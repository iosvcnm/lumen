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

    // 几何 A：三条线段手绘，外接框严格以 (cx,cy) 为中心。
    // 与射线/圆环共用同一几何基准，彻底脱离字体基线与 DPI 行高差异。
    Pen ap(c, r * 0.10f);
    ap.SetStartCap(LineCapRound);
    ap.SetEndCap(LineCapRound);
    const float hw = r * 0.32f;          // 半宽
    const float hh = r * 0.40f;          // 半高
    const float topY = cy - hh;
    const float botY = cy + hh;
    g.DrawLine(&ap, cx - hw, botY, cx, topY);   // 左斜
    g.DrawLine(&ap, cx, topY, cx + hw, botY);   // 右斜
    const float barY = cy + hh * 0.12f;         // 横杠略低于中心，保持 A 的字形识别
    const float barHalf = hw * 0.56f;           // 两端恰好搭在两条斜腿上
    g.DrawLine(&ap, cx - barHalf, barY, cx + barHalf, barY);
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

// —— 字标：系统无衬线 SemiBold 小写 lumen + 适度宽字距，3 层微偏移内雕 ——
// 直接绘入静态层缓存（g_baseBmp，仅 DPI/主题/尺寸变化时重建），运行时零额外开销。
// 字体逐级回退：Segoe UI Semibold → Segoe UI Bold → Microsoft YaHei UI Bold
static const FontFamily* LogoFamily(int& style){
    static FontFamily*  fam  = nullptr;
    static int          sty  = FontStyleRegular;
    static bool         done = false;
    if (!done) {
        done = true;
        struct Cand { const wchar_t* name; int style; };
        const Cand cands[3] = {
            { L"Segoe UI Semibold",     FontStyleRegular },
            { L"Segoe UI",               FontStyleBold   },
            { L"Microsoft YaHei UI",     FontStyleBold   },
        };
        for (const Cand& c : cands) {
            FontFamily* f = new FontFamily(c.name);
            if (f->GetLastStatus() == Ok) { fam = f; sty = c.style; break; }
            delete f;
        }
    }
    style = sty;
    return fam;
}

// 3D 陶瓷内雕：左上 (-1,-1) 暗影 → 右下 (+1,+1) 高光 → 原位柔和主体色
void DrawWordmark(Graphics& g, float cx, float cy){
    int style = FontStyleBold;
    const FontFamily* fam = LogoFamily(style);
    if (!fam) return;
    const float  size  = 29.f;    // 逻辑 px：紧凑字号
    const float  track = 5.f;     // 字距（逻辑 px）
    const wchar_t word[6] = L"lumen";
    Font        f(fam, size, style, UnitPixel);
    StringFormat typ(StringFormat::GenericTypographic());   // 排版度量：无内边距，字距可控
    typ.SetFormatFlags(StringFormatFlagsNoClip | StringFormatFlagsNoWrap);

    // 逐字测量并排布（GDI+ 无字距属性，逐字绘制等价于均匀加宽字距）
    float adv[5], total = 0.f;
    for (int i = 0; i < 5; ++i) {
        RectF m;
        g.MeasureString(word + i, 1, &f, PointF(0, 0), &typ, &m);
        adv[i] = m.Width;
        total += m.Width + track;
    }
    total -= track;
    const float x0 = cx - total * 0.5f;
    // 竖直：以墨迹视觉中心（约基线上方 0.36em，x-height 与 ascender 之间）对齐 cy
    const float em     = (float)fam->GetEmHeight(style);
    const float ascent = em > 0.f ? (float)fam->GetCellAscent(style) * size / em : size * 0.8f;
    const float top    = cy + 0.36f * size - ascent;

    auto paint = [&](float dx, float dy, Color c) {
        SolidBrush b(c);
        float x = x0;
        for (int i = 0; i < 5; ++i) {
            g.DrawString(word + i, 1, &f, PointF(x + dx, top + dy), &typ, &b);
            x += adv[i] + track;
        }
    };
    TextRenderingHint old = g.GetTextRenderingHint();
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);
    paint(-1.f, -1.f, g_dark ? Color(0xAA, 0x05, 0x08, 0x0D) : Color(0x55, 0x8B, 0x9B, 0xB6));   // 左上暗影
    paint( 1.f,  1.f, g_dark ? Color(0x33, 0x6C, 0x86, 0xA6) : Color(0xDD, 0xFF, 0xFF, 0xFF));   // 右下高光
    // 主体：日间 = 进度弧同款海蓝，夜间 = 刻度/进度条同款暖金
    paint( 0.f,  0.f, g_dark ? Color(0xFF, 0xF2, 0xBE, 0x63) : Color(0xFF, 0x5B, 0x9C, 0xE4));
    g.SetTextRenderingHint(old);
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

void EnsureGlowSprite(){
    if (g_glowBmp && g_glowDark == g_dark) return;
    delete g_glowBmp;
    const int S = 64;
    g_glowBmp = new Bitmap(S, S, PixelFormat32bppPARGB);
    Graphics gg(g_glowBmp);
    gg.SetSmoothingMode(SmoothingModeAntiAlias);
    GraphicsPath gp;
    gp.AddEllipse(0.f, 0.f, (float)S, (float)S);
    PathGradientBrush pgb(&gp);
    pgb.SetCenterColor(g_neu.dotGlow);
    Color t(0, g_neu.dotGlow.GetR(), g_neu.dotGlow.GetG(), g_neu.dotGlow.GetB());
    int n = 1;
    pgb.SetSurroundColors(&t, &n);
    pgb.SetFocusScales(0.25f, 0.25f);
    gg.FillPath(&pgb, &gp);
    g_glowDark = g_dark;
}

void DrawSquircleHousing(Graphics& g, RectF r, float radius){
    // 投影偏移/扩散加大约 18%，让底座与面板背景拉开层级
    DrawNeumorphicShadow(g, r, radius, 7.f, 10.f, 18.f, g_neu.shadow, 12);
    // 唇边倒角：外扩 3.5px 的一圈，左上提亮、右下压暗，形成可见厚度
    RectF lip(r.X - 3.5f, r.Y - 3.5f, r.Width + 7.f, r.Height + 7.f);
    GraphicsPath lp;
    AddSquirclePath(lp, lip, radius + 3.5f);
    LinearGradientBrush lb(PointF(lip.X, lip.Y), PointF(lip.GetRight(), lip.GetBottom()),
                           MixC(g_neu.bgBase, g_neu.highlight, g_dark ? 0.50f : 0.90f),
                           MixC(g_neu.bgBase, g_neu.shadow, g_dark ? 0.55f : 0.40f));
    g.FillPath(&lb, &lp);
    GraphicsPath p;
    AddSquirclePath(p, r, radius);
    LinearGradientBrush body(PointF(r.X, r.Y), PointF(r.GetRight(), r.GetBottom()),
                             MixC(g_neu.bgBase, g_neu.highlight, g_dark ? 0.55f : 0.65f),
                             MixC(g_neu.bgBase, g_neu.shadow, 0.30f));
    g.FillPath(&body, &p);
    Color cs[3] = { g_neu.highlight, Color(0, 0, 0, 0), g_neu.shadow };
    REAL pos[3] = { 0.f, 0.45f, 1.f };
    LinearGradientBrush edge(PointF(r.X, r.Y), PointF(r.GetRight(), r.GetBottom()),
                             g_neu.highlight, g_neu.shadow);
    edge.SetInterpolationColors(cs, pos, 3);
    Pen ep(&edge, 1.6f);
    g.DrawPath(&ep, &p);
}

void DrawRecessedTrackWell(Graphics& g){
    GraphicsPath ring;
    ring.AddEllipse(KNOB_CX - WELL_OUTER, KNOB_CY - WELL_OUTER, WELL_OUTER * 2, WELL_OUTER * 2);
    ring.AddEllipse(KNOB_CX - WELL_INNER, KNOB_CY - WELL_INNER, WELL_INNER * 2, WELL_INNER * 2);
    ring.SetFillMode(FillModeAlternate);
    // 凹槽底色加深一档，强化"刻进面板"的凹陷感
    SolidBrush w(MixC(g_neu.trackWell, g_neu.shadow, 0.18f));
    g.FillPath(&w, &ring);
    // 槽内左上内阴影（强化）
    DrawInnerShadowClip(g, ring, 1.6f, 2.0f, 9.f, g_neu.shadow, 6);
    // 槽内右下反光
    DrawInnerShadowClip(g, ring, -1.0f, -1.4f, 5.f, g_neu.highlight, 4);
    // 槽外右下 1px 白亮反光：凹槽外壁右下缘受左上光照产生的高光
    {
        float rr = WELL_OUTER + 1.f;
        Pen rimHi(MixC(g_neu.highlight, g_neu.bgBase, 0.35f), 1.f);
        g.DrawArc(&rimHi, KNOB_CX - rr, KNOB_CY - rr, rr * 2, rr * 2, -35.f, 110.f);
    }
}

Bitmap* LoadPngFromResource(HINSTANCE hInst, int resId){
    HRSRC hRes = FindResourceW(hInst, MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!hRes) return nullptr;
    DWORD size = SizeofResource(hInst, hRes);
    HGLOBAL hMem = LoadResource(hInst, hRes);
    if (!hMem) return nullptr;
    void* pData = LockResource(hMem);
    if (!pData) return nullptr;
    HGLOBAL hCopy = GlobalAlloc(GMEM_MOVEABLE, size);
    if (!hCopy) return nullptr;
    void* pCopy = GlobalLock(hCopy);
    if (!pCopy) { GlobalFree(hCopy); return nullptr; }
    memcpy(pCopy, pData, size);
    GlobalUnlock(hCopy);
    IStream* pStream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(hCopy, TRUE, &pStream))) { GlobalFree(hCopy); return nullptr; }
    Bitmap* bmp = Bitmap::FromStream(pStream);
    pStream->Release();
    if (bmp && bmp->GetLastStatus() != Ok) { delete bmp; return nullptr; }
    return bmp;
}

void DrawDialBase(Graphics& g){
    // 旧版 3D 底图（轨道槽 + 立体旋钮原样保留），只用居中正圆裁掉最外层 Squircle 方形底座
    if (!g_dialBmp || g_dialBmpDark != g_dark) {
        delete g_dialBmp;
        g_dialBmp = LoadPngFromResource(GetModuleHandleW(nullptr),
                                        g_dark ? IDR_DIAL_DARK : IDR_DIAL_LIGHT);
        g_dialBmpDark = g_dark;
    }
    if (!g_dialBmp) {                         // 兜底：底图资源缺失时纯 GDI+ 同心绘制
        DrawRecessedTrackWell(g);
        DrawKnobBase(g);
        return;
    }
    RectF circ(KNOB_CX - DIAL_CLIP_R, KNOB_CY - DIAL_CLIP_R, DIAL_CLIP_R * 2, DIAL_CLIP_R * 2);
    // 正圆外缘：135° 柔和圆形投影，让圆形轨道台面融进面板背景
    DrawNeumorphicShadow(g, circ, DIAL_CLIP_R, 3.f, 5.f, 9.f,
                         g_dark ? Color(0xAA, 0x04, 0x07, 0x0C) : g_neu.shadow, 9);

    InterpolationMode im = g.GetInterpolationMode();
    PixelOffsetMode  pm = g.GetPixelOffsetMode();
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    {
        // 居中正圆路径裁剪：方形底座的四条边与四个圆角全部落在裁剪之外
        GraphicsPath clip;
        clip.AddEllipse(circ);
        GraphicsState st = g.Save();
        g.SetClip(&clip);
        g.DrawImage(g_dialBmp, RectF(KNOB_CX - DIAL_CANVAS * 0.5f, KNOB_CY - DIAL_CANVAS * 0.5f,
                                     DIAL_CANVAS, DIAL_CANVAS));
        g.Restore(st);
    }
    g.SetInterpolationMode(im);
    g.SetPixelOffsetMode(pm);
    // 正圆外缘 1px 极淡轮廓：交代圆形台面的边界，不形成描边感
    Pen edge(Color((BYTE)(g_dark ? 60 : 70), g_neu.shadow.GetR(), g_neu.shadow.GetG(), g_neu.shadow.GetB()), 1.f);
    g.DrawEllipse(&edge, circ);
}

void DrawKnobBase(Graphics& g){
    if (!g_knobBmp || g_knobBmpDark != g_dark) {
        delete g_knobBmp;
        g_knobBmp = LoadPngFromResource(GetModuleHandleW(nullptr),
                                        g_dark ? IDR_KNOB_DARK : IDR_KNOB_LIGHT);
        g_knobBmpDark = g_dark;
    }
    if (!g_knobBmp) { DrawPhysicalKnob(g); return; }   // 兜底
    InterpolationMode im = g.GetInterpolationMode();
    PixelOffsetMode  pm = g.GetPixelOffsetMode();
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    g.DrawImage(g_knobBmp, RectF(KNOB_CX - KNOB_CANVAS * 0.5f, KNOB_CY - KNOB_CANVAS * 0.5f,
                                 KNOB_CANVAS, KNOB_CANVAS));
    g.SetInterpolationMode(im);
    g.SetPixelOffsetMode(pm);
}

void DrawDialHoles(Graphics& g){
    const int N = DIAL_N;
    for (int i = 0; i < N; ++i) {
        double a = (ARC_START + ARC_SPAN * i / (N - 1)) * PI / 180.0;
        float x = KNOB_CX + DIAL_DOT_R * (float)cos(a);
        float y = KNOB_CY + DIAL_DOT_R * (float)sin(a);
        const float r = DOT_BASE_R * 0.72f;   // 未激活孔略小于激活点
        SolidBrush hole(g_neu.dotOff);
        g.FillEllipse(&hole, x - r, y - r, r * 2, r * 2);
        // 底缘微高光：低 Alpha 细弧，只交代"凹坑"，不形成白色杂点
        Pen hi(Color((BYTE)(g_dark ? 34 : 62), 255, 255, 255), 0.7f);
        g.DrawArc(&hi, x - r + 0.4f, y - r + 0.4f, (r - 0.4f) * 2, (r - 0.4f) * 2, 25, 130);
    }
}

void DrawPhysicalKnob(Graphics& g){
    RectF skirt(KNOB_CX - KNOB_SKIRT_R, KNOB_CY - KNOB_SKIRT_R,
                KNOB_SKIRT_R * 2, KNOB_SKIRT_R * 2);
    DrawNeumorphicShadow(g, skirt, KNOB_SKIRT_R, 3.f, 5.f, 9.f, g_neu.shadow, 8);

    // 裙边：比顶盖深一档，形成台阶
    SolidBrush sk(MixC(g_neu.bgBase, g_neu.shadow, 0.30f));
    g.FillEllipse(&sk, skirt.X, skirt.Y, skirt.Width, skirt.Height);
    // 裙边高光：整圈均匀低 Alpha 双层柔环，圆周上没有任何起止角
    Pen skHi(Color((BYTE)(g_dark ? 40 : 86), 255, 255, 255), 1.4f);
    g.DrawEllipse(&skHi, skirt.X + 1.0f, skirt.Y + 1.0f, skirt.Width - 2.0f, skirt.Height - 2.0f);
    Pen skHi2(Color((BYTE)(g_dark ? 22 : 44), 255, 255, 255), 1.6f);
    g.DrawEllipse(&skHi2, skirt.X + 2.2f, skirt.Y + 2.2f, skirt.Width - 4.4f, skirt.Height - 4.4f);

    // 顶盖接触阴影：向下偏移的软影，制造"盖在裙边上"的高度
    {
        SolidBrush cs(Color((BYTE)(g_dark ? 90 : 55), g_neu.shadow.GetR(),
                            g_neu.shadow.GetG(), g_neu.shadow.GetB()));
        g.FillEllipse(&cs, KNOB_CX - KNOB_CAP_R - 1.f, KNOB_CY - KNOB_CAP_R + 3.5f,
                      (KNOB_CAP_R + 1.f) * 2, (KNOB_CAP_R + 1.f) * 2);
    }

    RectF cap(KNOB_CX - KNOB_CAP_R, KNOB_CY - KNOB_CAP_R, KNOB_CAP_R * 2, KNOB_CAP_R * 2);
    // 顶盖高光主体由填充渐变承担（连续、无端点）：左上接近纯白，右下压深一档
    LinearGradientBrush cg(PointF(cap.X, cap.Y), PointF(cap.GetRight(), cap.GetBottom()),
                           MixC(g_neu.bgBase, g_neu.highlight, g_dark ? 0.60f : 0.95f),
                           MixC(g_neu.bgBase, g_neu.shadow, g_dark ? 0.34f : 0.26f));
    g.FillEllipse(&cg, cap.X, cap.Y, cap.Width, cap.Height);

    // 顶缘光：整圈均匀低 Alpha 多层柔环（沿圆周没有起止角，物理上不可能出现硬截断），
    // 由内到外逐层递减 ≈ 1.5px 径向羽化。
    {
        struct { float inset; BYTE aL, aD; float w; } rings[] = {
            { 1.2f, 120, 55, 1.0f }, { 2.1f, 78, 36, 1.2f },
            { 3.1f, 46, 22, 1.4f }, { 4.2f, 24, 12, 1.6f },
        };
        for (auto& rg : rings) {
            Pen p(Color((BYTE)(g_dark ? rg.aD : rg.aL), 255, 255, 255), rg.w);
            g.DrawEllipse(&p, cap.X + rg.inset, cap.Y + rg.inset,
                          cap.Width - rg.inset * 2, cap.Height - rg.inset * 2);
        }
        // 右下暗影仍用渐变（起点 Alpha 0，天然不可见）
        RectF rim(cap.X + 0.9f, cap.Y + 0.9f, cap.Width - 1.8f, cap.Height - 1.8f);
        LinearGradientBrush shG(PointF(cap.X, cap.Y), PointF(cap.GetRight(), cap.GetBottom()),
                                Color(0, g_neu.shadow.GetR(), g_neu.shadow.GetG(), g_neu.shadow.GetB()),
                                Color((BYTE)(g_dark ? 165 : 95), g_neu.shadow.GetR(),
                                      g_neu.shadow.GetG(), g_neu.shadow.GetB()));
        Pen shP(&shG, 1.7f);
        g.DrawEllipse(&shP, rim);
    }
}

void DrawEngravedCenterIcon(Graphics& g){
    const float R = ICON_R;
    Pen ringSh(Color((BYTE)(g_dark ? 45 : 38), g_neu.shadow.GetR(),
                     g_neu.shadow.GetG(), g_neu.shadow.GetB()), 1.f);
    g.DrawEllipse(&ringSh, KNOB_CX - R, KNOB_CY - R, R * 2, R * 2);
    Pen ringHi(Color((BYTE)(g_dark ? 34 : 120), 255, 255, 255), 1.f);
    g.DrawArc(&ringHi, KNOB_CX - R, KNOB_CY - R, R * 2, R * 2, -20, 115);

    const float IR = ICON_IR;
    Color base = g_pal.icon;
    Color dk = MixC(base, g_neu.shadow, 0.75f);
    Color lt = MixC(base, g_neu.highlight, 0.85f);
    if (g_dark) {
        GraphicsPath gp;
        float glR = ICON_R * 1.15f;
        gp.AddEllipse(KNOB_CX - glR, KNOB_CY - glR, glR * 2, glR * 2);
        PathGradientBrush pgb(&gp);
        pgb.SetCenterColor(Color(58, base.GetR(), base.GetG(), base.GetB()));
        Color gt(0, base.GetR(), base.GetG(), base.GetB());
        int gn = 1;
        pgb.SetSurroundColors(&gt, &gn);
        pgb.SetFocusScales(0.18f, 0.18f);
        g.FillPath(&pgb, &gp);
        DrawMoon(g, KNOB_CX - 1.f, KNOB_CY - 1.f, IR, Color(0x66, 0x06, 0x0A, 0x10)); // 暗影底衬：微凹雕刻感
        DrawMoon(g, KNOB_CX - 1.2f, KNOB_CY - 1.2f, IR, dk);
        DrawMoon(g, KNOB_CX + 1.2f, KNOB_CY + 1.2f, IR, MixC(base, g_neu.highlight, 0.55f));
        DrawMoon(g, KNOB_CX, KNOB_CY, IR, base);
    } else {
        DrawSun(g, KNOB_CX - 1.2f, KNOB_CY - 1.2f, IR, dk);
        DrawSun(g, KNOB_CX + 1.2f, KNOB_CY + 1.2f, IR, lt);
        DrawSun(g, KNOB_CX, KNOB_CY, IR, base);
    }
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

// 同色系新拟物胶囊本体（显示器下拉框 / HDR 开关共用）：与底座同色系，不做彩色填充。
// inset=false：微凸（右下柔投影 + 左上受光渐变）；inset=true：微凹（左上内阴影 + 右下内反光）
static void DrawNeuPillBody(Graphics& g, RectF r, bool inset, bool hot){
    GraphicsPath p;
    AddSquirclePath(p, r, r.Height / 2.f);
    if (!inset) {
        DrawNeumorphicShadow(g, r, r.Height / 2.f, 1.5f, 2.5f, 6.f, g_neu.shadow, 6);
        LinearGradientBrush body(PointF(r.X, r.Y), PointF(r.GetRight(), r.GetBottom()),
                                 MixC(g_neu.bgBase, g_neu.highlight, hot ? 0.50f : 0.35f),
                                 MixC(g_neu.bgBase, g_neu.shadow, 0.10f));
        g.FillPath(&body, &p);
    } else {
        LinearGradientBrush body(PointF(r.X, r.Y), PointF(r.GetRight(), r.GetBottom()),
                                 MixC(g_neu.bgBase, g_neu.shadow, hot ? 0.14f : 0.10f),
                                 MixC(g_neu.bgBase, g_neu.highlight, hot ? 0.10f : 0.06f));
        g.FillPath(&body, &p);
        DrawInnerShadowClip(g, p, 1.2f, 1.6f, 5.f, g_neu.shadow, 5);
        DrawInnerShadowClip(g, p, -0.9f, -1.2f, 4.f, g_neu.highlight, 4);
    }
}

// HDR 字形：与字标同一字族，在 box 内按墨迹包围盒精确居中；outline 非空时先描一圈 1px 微边再填充
static void DrawHdrGlyphs(Graphics& g, const RectF& box, Color fill, const Color* outline){
    int style = FontStyleBold;
    const FontFamily* fam = LogoFamily(style);
    if (!fam) return;
    const float size = 15.f;
    GraphicsPath tp;
    tp.AddString(L"HDR", -1, fam, style, size, PointF(0, 0), nullptr);
    RectF b;
    tp.GetBounds(&b);
    Matrix m;
    m.Translate(box.X + (box.Width - b.Width) * 0.5f - b.X,
                box.Y + (box.Height - b.Height) * 0.5f - b.Y);
    tp.Transform(&m);
    if (outline) {
        Pen op(*outline, 1.f);
        op.SetLineJoin(LineJoinRound);
        g.DrawPath(&op, &tp);
    }
    SolidBrush fb(fill);
    g.FillPath(&fb, &tp);
}

// 面板卡片：平坦哑光底色 + 1px 淡轮廓（主面板与设置页共用同一函数，保证两者完全一致）。
// 不做四边枕形内阴影 / 内高光：主体保持平整平面。
void FillPanelCard(Graphics& g, int W, int H){
    GraphicsPath card;
    RoundRect(card, RectF(0, 0, (float)W, (float)H), 40.f);
    if (g_dark) {
        // 深色：垂直渐变（顶部略亮 → 底部更深）
        LinearGradientBrush bg(PointF(0, 0), PointF(0.f, (float)H),
                               Color(0xFF, 0x23, 0x30, 0x40),
                               Color(0xFF, 0x17, 0x20, 0x2B));
        g.FillPath(&bg, &card);
    } else {
        LinearGradientBrush bg(PointF(0, 0), PointF((float)W, (float)H), g_pal.bg1, g_pal.bg2);
        g.FillPath(&bg, &card);
    }
    Pen border(g_pal.border, 1.f);
    g.DrawPath(&border, &card);
    if (g_dark) {
        // 深色下在暗色桌面易丢失窗口边界：叠一条左上亮→右下暗的 1px 渐变轮廓
        LinearGradientBrush rim(PointF(0, 0), PointF((float)W, (float)H),
                                Color(0x70, 0x90, 0xB0, 0xD4),
                                Color(0x30, 0x5A, 0x74, 0x92));
        Pen rp(&rim, 1.f);
        g.DrawPath(&rp, &card);
    }
}

void DrawPanelStatic(Graphics& g, int W, int H){
    FillPanelCard(g, W, H);
    // 顶部字标：SemiBold 小写 lumen，3 层微偏移内雕（与旋钮凹槽顶部、面板上缘等距）
    DrawWordmark(g, W / 2.f, LOGO_CY);

    // —— 纯 GDI+ 同心旋钮：凹槽环 → 点阵孔 → 中心图标 ——
    {
        DrawDialBase(g);
        DrawDialHoles(g);
        DrawEngravedCenterIcon(g);
    }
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

    // 旋钮暖金环境漫反射（仅深色）：围绕当前角度的大半径低透明光晕，随亮度方向移动。
    // 必须放动态层——静态层缓存不随 g_val 重建，画在那里光晕不会跟随刻度。
    if (g_dark && g_val > 0) {
        double ga = (ARC_START + ARC_SPAN * g_val / 100.0) * PI / 180.0;
        float gd = DIAL_DOT_R * 0.68f;
        float gx = KNOB_CX + gd * (float)cos(ga);
        float gy = KNOB_CY + gd * (float)sin(ga);
        float gr = KNOB_CAP_R * 0.85f;
        GraphicsPath gp;
        gp.AddEllipse(gx - gr, gy - gr, gr * 2, gr * 2);
        PathGradientBrush pg(&gp);
        pg.SetCenterColor(Color(0x1C, 0xFF, 0xE0, 0x9A));
        Color ge(0x00, 0xF5, 0xB9, 0x52);
        int gn = 1;
        pg.SetSurroundColors(&ge, &gn);
        pg.SetFocusScales(0.25f, 0.25f);
        g.FillPath(&pg, &gp);
    }

    // 外层凹陷弧槽（画在蓝条之前）：与蓝条同 (cx,cy)/R_arc/起止角，圆头弧经 Widen 展宽成槽；
    // 槽内做真实内凹——左上内壁受影、右下内壁反光，蓝条随后居中嵌在槽底
    {
        auto buildGroove = [](GraphicsPath& p) {
            p.AddArc(KNOB_CX - ARC_R, KNOB_CY - ARC_R, ARC_R * 2, ARC_R * 2, ARC_START, ARC_SPAN);
            Pen gp(Color(255, 0, 0, 0), W_GROOVE);
            gp.SetStartCap(LineCapRound);
            gp.SetEndCap(LineCapRound);
            p.Widen(&gp);
        };
        GraphicsPath groove;
        buildGroove(groove);
        Color grooveBase = g_dark ? Color(255, 0x09, 0x0E, 0x15) : Color(255, 0xD2, 0xDC, 0xE8);
        SolidBrush gb(grooveBase);
        g.FillPath(&gb, &groove);
        // 深色：凹槽外唇边 1px 微弱冷灰蓝反光，让槽与金条对比更锐利
        if (g_dark) {
            float lr = ARC_R + W_GROOVE * 0.5f + 0.5f;
            Pen lip(Color(0x38, 0x6A, 0x85, 0xA8), 1.f);
            g.DrawArc(&lip, KNOB_CX - lr, KNOB_CY - lr, lr * 2, lr * 2, ARC_START, ARC_SPAN);
        }

        GraphicsState gst = g.Save();
        g.SetClip(&groove);
        // 内壁深度：3 层渐变偏移（全部用填充，避免对 Widen 路径描边时画到槽中线）。
        // 每层 = 整槽铺 1/3 透明度 → 同一路径朝对侧偏移后用槽底色盖回，只留一条边带；
        // 偏移 3.5 → 2.5 → 1.5 逐层叠加，最内壁三色叠加最浓，向外逐级衰减
        const float offs[3] = { 3.5f, 2.5f, 1.5f };
        auto band = [&](float dx, float dy, Color c) {
            SolidBrush lb(Color((BYTE)(c.GetAlpha() / 3), c.GetR(), c.GetG(), c.GetB()));
            for (float o : offs) {
                g.FillPath(&lb, &groove);
                GraphicsPath shift;
                buildGroove(shift);
                Matrix m;
                m.Translate(dx * o, dy * o);
                shift.Transform(&m);
                g.FillPath(&gb, &shift);
            }
        };
        // 左上内壁受影（条带露在左上 → 路径向右下偏移）
        band(1.f, 1.f, g_dark ? Color(0xDD, 0x03, 0x05, 0x08) : Color(0x88, 0x83, 0x97, 0xB0));
        // 右下内壁反光
        band(-1.f, -1.f, g_dark ? Color(0x44, 0x6E, 0x88, 0xAA) : Color(0xCC, 0xFF, 0xFF, 0xFF));
        g.Restore(gst);   // = ResetClip + 还原之前状态
    }

    // 进度条（外轨）：钟面 210° 起顺时针 300°×pct，圆头；居中嵌在凹陷弧槽底，两侧露出槽底
    if (g_val > 0) {
        const float barW = g_dark ? ARC_W_DARK : ARC_W;
        RectF arcRect(KNOB_CX - ARC_R, KNOB_CY - ARC_R, ARC_R * 2, ARC_R * 2);
        double sweep = ARC_SPAN * g_val / 100.0;
        if (sweep > 360.0) sweep = 360.0;
        if (g_dark) {
            // 深色：外发光先画、收紧到只比金条宽 3.5px（不糊开），再压上金条本体
            Pen glow(Color(0x66, 0xE5, 0x9E, 0x34), barW + 3.5f);
            glow.SetStartCap(LineCapRound);
            glow.SetEndCap(LineCapRound);
            g.DrawArc(&glow, arcRect, ARC_START, (REAL)sweep);
        }
        Color a1 = g_dark ? Color(255, 0xFF, 0xD8, 0x7D) : Color(255, 0x93, 0xC9, 0xFA);
        Color a2 = g_dark ? Color(255, 0xE5, 0x9E, 0x34) : Color(255, 0x5B, 0x9C, 0xE4);
        LinearGradientBrush ag(PointF(arcRect.X, arcRect.Y), PointF(arcRect.GetRight(), arcRect.GetBottom()), a1, a2);
        Pen arcPen(&ag, barW);
        arcPen.SetStartCap(LineCapRound);
        arcPen.SetEndCap(LineCapRound);
        g.DrawArc(&arcPen, arcRect, ARC_START, (REAL)sweep);
        if (!g_dark) {
            // 浅色：顶部内缘 1px 半透明白高光弧
            float hr = ARC_R - barW * 0.5f;
            RectF hiRect(KNOB_CX - hr, KNOB_CY - hr, hr * 2, hr * 2);
            Pen hi(Color(0x66, 0xFF, 0xFF, 0xFF), 1.f);
            hi.SetStartCap(LineCapRound);
            hi.SetEndCap(LineCapRound);
            g.DrawArc(&hi, hiRect, ARC_START, (REAL)sweep);
        }
    }

    // 内圈点阵：已过进度区间圆点略微放大 + 加深（浅 0xFF6B85A6 / 深 0xFFF2BE63）
    {
        // 旧版 300° 渐进发光刻度点环：起点→当前点半径 0.75x→1.15x、强度 65%→100%，当前点 1.35x 作焦点
        EnsureGlowSprite();
        const int N = DIAL_N;
        int cur = (int)lround(g_val / 100.0 * (N - 1));
        if (cur < 0) cur = 0;
        for (int i = 0; i <= cur; ++i) {
            double a = (ARC_START + ARC_SPAN * i / (N - 1)) * PI / 180.0;
            float x = KNOB_CX + DIAL_DOT_R * (float)cos(a);
            float y = KNOB_CY + DIAL_DOT_R * (float)sin(a);
            float tt = (cur > 0) ? (float)i / (float)cur : 1.0f;
            float r = DOT_BASE_R * (0.75f + 0.40f * tt);
            float w = 0.62f + 0.38f * tt;                  // 视觉强度 65% → 100%
            bool isCur = (i == cur);
            if (isCur) r = DOT_BASE_R * 1.35f;

            g.DrawImage(g_glowBmp, RectF(x - r * 2.8f, y - r * 2.8f, r * 5.6f, r * 5.6f));
            if (g_dark) {
                // 暖白金核心 + 琥珀金外层（不透明混色，避免下层凹孔透出成"甜甜圈"）
                Color body = MixC(g_neu.trackWell, g_neu.dotOn, w);
                SolidBrush core(body);
                g.FillEllipse(&core, x - r, y - r, r * 2, r * 2);
                SolidBrush hot(MixC(body, Color(255, 228, 160), 0.72f));
                g.FillEllipse(&hot, x - r * 0.45f, y - r * 0.45f, r * 0.9f, r * 0.9f);
            } else {
                Color body = MixC(g_neu.trackWell, Color(0x4B, 0x64, 0x84), w);
                SolidBrush core(body);
                g.FillEllipse(&core, x - r, y - r, r * 2, r * 2);
                if (isCur) {
                    // 双层环：紧贴点缘，不留浅色缝隙
                    Pen ring(Color(135, 0x4B, 0x64, 0x84), 1.3f);
                    g.DrawEllipse(&ring, x - r - 0.9f, y - r - 0.9f, (r + 0.9f) * 2, (r + 0.9f) * 2);
                }
            }
        }
    }

    // 中心缺口：凹进去的小圆窝（随角度旋转），深色凹陷 + 左上内阴影 + 右下反光
    {
        double ang = ARC_START + ARC_SPAN * g_val / 100.0;
        double ra = ang * PI / 180.0;
        float nx = KNOB_CX + NOTCH_R * (float)cos(ra);
        float ny = KNOB_CY + NOTCH_R * (float)sin(ra);
        const float NR = 6.f;
        SolidBrush nb(MixC(g_neu.bgBase, g_neu.shadow, 0.40f));
        g.FillEllipse(&nb, nx - NR, ny - NR, NR * 2, NR * 2);
        // 左上内阴影：凹窝上缘暗
        Pen ns(g_neu.shadow, 1.1f);
        g.DrawArc(&ns, nx - NR + 0.5f, ny - NR + 0.5f, (NR - 0.5f) * 2, (NR - 0.5f) * 2, 150.f, 160.f);
        // 右下反光：凹窝下缘亮
        Pen nh(MixC(g_neu.highlight, g_neu.bgBase, 0.35f), 1.0f);
        g.DrawArc(&nh, nx - NR + 0.8f, ny - NR + 0.8f, (NR - 0.8f) * 2, (NR - 0.8f) * 2, -25.f, 120.f);
    }

    // 百分比：浅色深蓝 / 深色琥珀（与进度弧同源）
    wchar_t buf[16];
    swprintf(buf, 16, L"%d%%", g_val);
    Font fv(L"Consolas", 42, FontStyleBold, UnitPixel);   // 缩小 4px：与底座下缘留出呼吸，等宽字形拖动不抖
    SolidBrush pb3(g_neu.textPrimary);   // 规范 4.5：浅 #2E435C / 深 #F2BE63
    g.DrawString(buf, -1, &fv, RectF(0, PCT_Y, (float)W, 52), &sf, &pb3);

    // 遮罩补暗：百分比右侧画小月亮微标（SDR 白电平触底后由遮罩继续压暗）
    if (g_sdrOverlay.load()) {
        RectF pm;
        g.MeasureString(buf, -1, &fv, PointF(0, 0), &pm);
        DrawMoon(g, W / 2.f + pm.Width / 2.f + 17.f, PCT_Y + 26.f, 7.f, g_neu.dotOn);
    }

    // 显示器下拉胶囊：独立水平居中（中心 = 0.50W，与字标/旋钮/百分比同轴），HDR 按钮另置右侧
    float pillX = ((float)W - PILL_W) / 2.f;
    RectF pill(pillX, PILL_Y, PILL_W, PILL_H);
    {
        DrawNeuPillBody(g, pill, g_menuOpen || g_pressIdx == 0, g_hover == 0);
        GraphicsPath pp2;
        // 内凹文字槽：内缩 3px，左上内阴影 + 右下反光
        RectF inner(pill.X + 3.f, pill.Y + 3.f, pill.Width - 6.f, pill.Height - 6.f);
        GraphicsPath ip;
        AddSquirclePath(ip, inner, inner.Height / 2.f);
        DrawInnerShadowClip(g, ip, 1.0f, 1.4f, 4.f, g_neu.shadow, 4);
        DrawInnerShadowClip(g, ip, -0.8f, -1.0f, 3.f, g_neu.highlight, 3);
    }

    std::wstring full = tr(S_ALLMON);
    if (g_mons.empty()) {
        full = tr(S_NOCTRL);
    } else if (g_sel >= 0 && g_sel < (int)g_mons.size()) {
        full = DisplayName(g_mons[g_sel]);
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

    // —— HDR 系统开关按钮：持久胶囊（替换原来的条件徽章）——
    {
        RectF chip = HdrBtnRect();
        bool selSingle = (g_sel >= 0 && g_sel < (int)g_mons.size());
        bool disabled  = selSingle && (g_mons[g_sel].wmi || !g_mons[g_sel].hdrCapable);
        bool hot = (g_hover == 5);
        bool pressed = (g_pressIdx == 5);

        // 胶囊本体：与下拉框同色系新拟物（不做彩色填充），仅用字形颜色表达开关态
        //   开启 = 微凸 + 强调色粗体（浅色海蓝 / 深色暖金）+ 1px 微边；关闭 = 微凹 + 灰蓝
        //   浅色 0xFF3A82CF / 微边 0x385BA0E8；深色 0xFFF2BE63 / 微边 0x44E8B45A；
        //   关闭字色 浅 0xFF8C9BB0 / 深 0xFF6B7B8E
        Color onFill = g_dark ? Color(0xFF, 0xF2, 0xBE, 0x63) : Color(0xFF, 0x3A, 0x82, 0xCF);
        Color onEdge = g_dark ? Color(0x44, 0xE8, 0xB4, 0x5A) : Color(0x38, 0x5B, 0xA0, 0xE8);
        Color offFill = g_dark ? Color(0xFF, 0x6B, 0x7B, 0x8E) : Color(0xFF, 0x8C, 0x9B, 0xB0);

        if (g_hdrSwitching) {
            // 切换中：内凹锁定 + 状态文案
            DrawNeuPillBody(g, chip, true, false);
            Font fs2(L"Microsoft YaHei UI", FS(11.f), FontStyleRegular, UnitPixel);
            SolidBrush stb(g_neu.textMuted);
            g.DrawString(tr(S_HDR_SWITCHING), -1, &fs2, chip, &sf, &stb);
        } else {
            bool inset = disabled || !hdrNow || pressed;   // 开启微凸（按下转凹）；关闭/禁用微凹
            DrawNeuPillBody(g, chip, inset, hot && !disabled);
            Color  fill = hdrNow ? onFill : offFill;
            Color* edge = nullptr;
            if (hdrNow && !disabled) edge = &onEdge;
            if (disabled) fill = MixC(offFill, g_neu.bgBase, 0.45f);   // 不支持 HDR：进一步置灰
            DrawHdrGlyphs(g, chip, fill, edge);
        }

        // 悬停提示：仅在「需要解释为什么点不动」时出现（不可用 / 需先选单屏）。
        // 可用态的「点击开启/关闭 HDR」属重复信息，点击即可，不再弹气泡。
        const wchar_t* tip = nullptr;
        if (hot) {
            if (!selSingle) tip = tr(S_HDR_MULTI);
            else if (disabled) tip = tr(S_HDR_DISABLED);
        }
        if (tip) {
            Font ft(L"Microsoft YaHei UI", FS(11.f), FontStyleRegular, UnitPixel);
            RectF box;
            g.MeasureString(tip, -1, &ft, PointF(0, 0), &box);
            float tw2 = box.Width + 24, th = 28;
            float tx = chip.X + chip.Width / 2 - tw2 / 2;
            if (tx + tw2 > (float)W - 8.f) tx = (float)W - 8.f - tw2;
            if (tx < 8.f) tx = 8.f;
            float ty = chip.Y - th - 8;
            GraphicsPath tp;
            RoundRect(tp, RectF(tx, ty, tw2, th), 10.f);
            SolidBrush tbg(g_pal.menuBg);
            g.FillPath(&tbg, &tp);
            Pen te(g_pal.pillEdge, 1.f);
            g.DrawPath(&te, &tp);
            g.DrawString(tip, -1, &ft, RectF(tx, ty, tw2, th), &sf, &tb);
        }
    }

    // —— 状态栏（固定单行，直观尼特型）——
    {
        SolidBrush hb(g_dark ? Color(255, 0x8A, 0x9B, 0xB0) : g_neu.textMuted);
        Font fh(L"Microsoft YaHei UI", FS(10.f), FontStyleRegular, UnitPixel);
        wchar_t hb2[96];
        const wchar_t* statText = nullptr;
        bool selSingle = (g_sel >= 0 && g_sel < (int)g_mons.size());

        ULONG wl = 0;
        if (selSingle) wl = g_mons[g_sel].sdrwl;
        else {
            for (auto& mm : g_mons) if (mm.hdr && mm.sdrwl) { wl = mm.sdrwl; break; }
            if (!wl) wl = g_hdrAnyWl.load();   // 屏被丢弃时仍显示真实白电平
        }
        int curNits = (int)(wl * 80 / 1000);
        int anchorNits = 0;
        if (selSingle) {
            std::wstring dev = g_mons[g_sel].gdiDev.empty() ? g_mons[g_sel].dev : g_mons[g_sel].gdiDev;
            auto it = g_sdrTargets.find(dev);
            if (it != g_sdrTargets.end()) anchorNits = it->second.anchorNits;
        }
        if (anchorNits <= 0) anchorNits = curNits;   // 尚未捕获锚点时退回当前值
        // lumen 主动接管时「当前 nit」跟随拨盘实时计算，避免读回 3s 轮询滞后
        if (selSingle && GammaActive() && !g_sdrOverlay.load()) {
            int live = anchorNits * g_val / 100;
            if (live >= 80) curNits = live;
        }

        if (g_hdrSwitching) {
            statText = tr(S_STAT_CALIB);
        } else if (selSingle && hdrNow) {
            if (g_gammaEngaged && g_sdrOverlay.load()) {
                swprintf(hb2, 96, tr(S_STAT_OVERLAY), anchorNits);
                statText = hb2;
                hb.SetColor(MixC(g_neu.textMuted, g_neu.dotOn, 0.65f));   // 「遮罩补暗中」微高亮
            } else {
                swprintf(hb2, 96, tr(S_STAT_HDR), anchorNits, curNits);
                statText = hb2;
            }
        } else if (selSingle && !hdrNow) {
            statText = tr(S_STAT_SDR);
        } else {
            statText = g_hdrAny.load() ? tr(S_STAT_MIXED) : tr(S_STAT_MIXED_NO);
        }
        g.DrawString(statText, -1, &fh, RectF(0, HINT_Y, (float)W, 16), &sf, &hb);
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
            gp.AddEllipse(cx - 13.f, BTN_CY - 13.f, 26.f, 26.f);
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
            // 图标尺寸按当前按钮比例（BTN_R 21.5）适配
            if (g_dark) DrawMoon(g, cx, BTN_CY, 10.f, ic);
            else        DrawCleanSun(g, cx, BTN_CY, 10.f, ic);
        }
        else if (i == 1) DrawAuto(g, cx, BTN_CY, 9.5f, ic);
        else if (i == 2) DrawGear(g, cx, BTN_CY, 10.f, ic);
        else DrawPower(g, cx, BTN_CY, 10.f, ic);
    }

    if (g_fail) {
        SolidBrush rb(g_pal.danger);
        Font fr(L"Microsoft YaHei UI", FS(9.f), FontStyleRegular, UnitPixel);
        // HDR 下 DDC 亮度被固件锁定时，直接指向设置页的软件调光，而不是让用户去查 DDC/CI
        const wchar_t* msg = (g_hdrAny.load() && g_failDdc.load()) ? tr(S_FAILHDR) : tr(S_FAIL);
        g.DrawString(msg, -1, &fr, RectF(0, (float)H - 18, (float)W, 14), &sf, &rb);
    }

    if (g_menuOpen) DrawMonitorMenu(g, W, H);
}

