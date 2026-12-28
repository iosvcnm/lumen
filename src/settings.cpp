// lumen settings — 设置页与校准页：几何/绘制/滚动
//
// 排版规格（按 100% DPI 屏幕像素书写，经 SU()/SFS() 换算到 400×570 逻辑坐标，定义见 lumen.h）：
//   页面外边距：左右 20 / 顶 16 / 底 16；顶部标题栏高 40，其下 12 到首个分组标题；
//   分组之间 18；分组标题 → 首项 8；单行项行高 36（带副标题说明项 48），同组相邻项间距 6；
//   左侧文字对齐于 20，右侧控件对齐于 W-20，文字与控件之间至少 12 留白。
//   字体层级（全局 Microsoft YaHei UI，含拉丁字形）：页面标题 15 SemiBold / 分组标题 11.5 SemiBold /
//   设置项 13 Regular / 辅助说明 11 Regular。该字族无 SemiBold 字重，SemiBold 档用 Bold 代替。
#include "lumen.h"

#define SET_FONT_L L"Microsoft YaHei UI"

static Color CItem(){ return g_dark ? Color(0xFF, 0xE6, 0xED, 0xF5) : Color(0xFF, 0x2B, 0x3D, 0x54); }   // 设置项主文字
static Color CAux(){  return g_dark ? Color(0xFF, 0x83, 0x95, 0xAB) : Color(0xFF, 0x6E, 0x80, 0x96); }   // 辅助灰蓝

// 高 h 的行内让高 child 的元素垂直居中
static float MidOf(float top, float h, float child){ return top + (h - child) * 0.5f; }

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

// 步进小圆钮：视觉直径 26，命中矩形同心外扩到 30。两列并排的行里总宽才放得下。
static const float MB_D = 26.f;
void MiniButton(Graphics& g, float x, float y, bool plus){
    SolidBrush bb(g_pal.pill);
    g.FillEllipse(&bb, x, y, MB_D, MB_D);
    Pen pp(g_pal.pillEdge, 1.f);
    g.DrawEllipse(&pp, x + 0.5f, y + 0.5f, MB_D - 1.f, MB_D - 1.f);
    Pen ip(g_pal.sub, 1.6f);
    ip.SetStartCap(LineCapRound);
    ip.SetEndCap(LineCapRound);
    float c = MB_D * 0.5f, a = 5.f;
    g.DrawLine(&ip, x + c - a, y + c, x + c + a, y + c);
    if (plus) g.DrawLine(&ip, x + c, y + c - a, x + c, y + c + a);
}
// 由命中矩形还原视觉圆（绘制与命中共用同一中心），并绘制
static void MiniAt(Graphics& g, const RectF& hit, bool plus){ MiniButton(g, hit.X + 2.f, hit.Y + 2.f, plus); }
// 步进钮命中矩形：x 为视觉圆左缘，top/rowH 决定所在行
static RectF MbHit(float x, float top, float rowH){ return RectF(x - 2.f, MidOf(top, rowH, MB_D) - 2.f, MB_D + 4.f, MB_D + 4.f); }

// 「亮度与显示」组内三个子区：定时亮度 / 智能降暗 / 硬件与兼容。
// 子区标题走辅助说明层级（11px Regular 辅助灰蓝），与 11.5px SemiBold 的分组标题区分。
static const float SEC_H    = SET_HH;              // 子区标题行高
static const float SEC_GAP  = 12.f / UI_SCALE;     // 上一项底部 → 子区标题顶部
static const float SEC_HEAD = SEC_H + SET_HGAP;    // 子区标题顶 → 首项
static const float SET_HDRWL_H     = 66.f / UI_SCALE;                  // HDR 内容亮度行（标签 + 滑轨 + 说明）
static const float SET_HDRWL_PITCH = SET_HDRWL_H + SET_ROW_GAP;

// 语义行 i → 行顶（相对 bodyY[4]）。行序：
//   定时亮度[0 定时昼夜亮度, 3 日间开始, 4 日间亮度, 8 夜间开始, 9 夜间亮度]
//   智能降暗[1 开关, 2 参数]  硬件与兼容[6 调光方式, 10 HDR 内容亮度, 5 DDC/步进, 7 硬件熄屏]
// 时间/亮度四行均为单列（标签 13px + 右侧「− 数值 +」）；点击处理仍用语义行 2/3 表示日间/夜间
static float AdvOffY(int i){
    const float head = SEC_HEAD;
    float y = head;                       // 0
    if (i == 0) return y;
    y += SET_ROW;                         // 3
    if (i == 3) return y;
    y += SET_ROW;                         // 4
    if (i == 4) return y;
    y += SET_ROW;                         // 8
    if (i == 8) return y;
    y += SET_ROW;                         // 9
    if (i == 9) return y;
    y += SET_ROW_H + SEC_GAP + head;      // 1
    if (i == 1) return y;
    y += SET_ROW;                         // 2
    if (i == 2) return y;
    y += SET_ROW_H + SEC_GAP + head;      // 6 调光方式（说明项）
    if (i == 6) return y;
    y += SET_ROW2;                        // 10 系统 HDR 内容亮度（滑块行）
    if (i == 10) return y;
    y += SET_HDRWL_PITCH;                 // 5 DDC 间隔 / 步进
    if (i == 5) return y;
    return y + SET_ROW;                   // 7 硬件熄屏（说明项）
}
static float AdvRowH(int i){ return (i == 10) ? SET_HDRWL_H : ((i == 6 || i == 7) ? SET_ROW2_H : SET_ROW_H); }
static float SetSecY(int sec){             // sec: 0=定时亮度, 1=智能降暗, 2=硬件与兼容
    return g_setLay.bodyY[4] + (sec == 0 ? 0.f : AdvOffY(sec == 1 ? 1 : 6) - SEC_HEAD);
}

static float GrpBodyH(int i){
    switch (i) {
    case 0:  return 4 * SET_ROW - SET_ROW_GAP;                 // 通用：4 行
    case 1:  return 3 * SET_ROW - SET_ROW_GAP;                 // 全局快捷键：3 行
    case 2:  return 3 * SET_ROW - SET_ROW_GAP;                 // 鼠标与键盘：3 行
    case 3:  return GH_CARD_H;                                 // 关于：GitHub 卡片
    default: return AdvOffY(7) + SET_ROW2_H;                   // 亮度与显示
    }
}

void RefreshSetLayout(){
    // 视觉顺序：通用(0) / 快捷键(1) / 鼠标与键盘(2) / 亮度与显示(4) / 关于(3)
    // 折叠位语义不变（bit3=关于、bit4=亮度），已保存的 SetFold 全部兼容
    static const int visOrder[5] = { 0, 1, 2, 4, 3 };
    float y = SET_VIEW_TOP;
    for (int vp = 0; vp < 5; ++vp) {
        int i = visOrder[vp];
        if (vp > 0) y += SET_GRP_GAP;          // 上一组末项（折叠时为标题）底 → 本组标题顶
        g_setLay.hdrY[i] = y;
        y += SET_HH;
        g_setLay.bodyY[i] = y + SET_HGAP;      // 分组标题 → 首项
        if (g_setFold & (1 << i)) y = g_setLay.bodyY[i] + GrpBodyH(i);
    }
    g_setLay.ghY = g_setLay.bodyY[3];
    g_setLay.total = y + SET_BOT_M;            // 末组底 + 底部外边距
}

int SettingsPageH(){ RefreshSetLayout(); return (int)ceilf(g_setLay.total); }

// 命中带 = 标题文字行 + 上下各让出的间距；命中判定里标题优先于行控件
RectF SetHeaderRect(int i){
    return RectF(SET_M, g_setLay.hdrY[i] - 6.f / UI_SCALE, SET_R - SET_M, SET_HH + SET_HGAP + 6.f / UI_SCALE);
}

// 说明项（48 行）里主文字占上半区 31，副标题占下半区；右侧控件与主文字行对齐
static const float SET_MAIN_H = 31.f / UI_SCALE;

float SetRowY(int i){ return g_setLay.bodyY[0] + i * SET_ROW; }

float SetHkY(int i){ return g_setLay.bodyY[1] + i * SET_ROW; }

float SetMouseRowY(int i){ return g_setLay.bodyY[2] + i * SET_ROW; }

float SetAdvRowY(int i){ return g_setLay.bodyY[4] + AdvOffY(i); }

RectF  SetToggleRect(int i){ return RectF(SET_R - 44.f, MidOf(SetRowY(i), SET_ROW_H, 24.f), 44.f, 24.f); }

RectF  SetAdvToggleRect(int i){
    return RectF(SET_R - 44.f, MidOf(SetAdvRowY(i), AdvRowH(i) == SET_ROW2_H ? SET_MAIN_H : SET_ROW_H, 24.f), 44.f, 24.f);
}

// 右侧（单列 / 第二列）控件组「− 数值 +」从右缘 SET_R 锚定（逻辑 px）：
//   + 视觉圆 26 | 2 | − 视觉圆 26 | 2 | 数值右缘
static const float VAL_R      = SET_R - 68.f;
static const float MB_MINUS_X = SET_R - 54.f;   // − 视觉圆左缘
static const float MB_PLUS_X  = SET_R - 26.f;   // + 视觉圆左缘
// 两列并排的行（降暗参数 / DDC 与步进）：第一列控件组紧跟在左侧标签之后
// （标签 → 控件 → 12 → 第二列标签 → 第二列控件组）。按「左侧标签 + 该行最宽数值」预留，
// 预留量大者整组右移 s：降暗行 6（"10 min"）/ DDC 行 8（"200 ms"）
static const float C1_VAL_R0   = SET_L + 116.f;  // 第一列数值右缘（s = 0）
static const float C1_MINUS_X0 = SET_L + 118.f;
static const float C1_PLUS_X0  = SET_L + 144.f;
static const float C2_L0       = SET_L + 180.f;  // 第二列标签左缘（距第一列 + 钮 12）
static const float COL2_LABEL_W = 72.f;          // 第二列标签固定可用宽度（4 个汉字 + GDI+ 字符边距）
static const float COL1_LABEL_SLACK = 44.f;      // 第一列标签可用宽度 = 数值右缘 − 44（已含 12 留白）

RectF  SetGammaValueRect(){ return RectF(SET_R - 126.f, MidOf(SetAdvRowY(6), SET_MAIN_H, 28.f), 126.f, 28.f); }

// —— 「系统 HDR 内容亮度」行：标签行 + 滑轨（80–480 nit，20 吸附）+ 说明行 ——
RectF SetHdrWlRowRect(){ return RectF(SET_L, SetAdvRowY(10), SET_R - SET_L, SET_HDRWL_H); }

RectF SetHdrWlTrackRect(){
    float cy = SetAdvRowY(10) + 34.f / UI_SCALE;      // 行内：标签 0–26 / 滑轨中心 34 / 说明 44–62
    return RectF(SET_L, cy - 14.f / UI_SCALE, SET_R - SET_L, 28.f / UI_SCALE);
}

bool HdrWlEnabled(){
    if (g_sel < 0 || g_sel >= (int)g_mons.size()) return false;
    const Mon& m = g_mons[g_sel];
    if (!m.hdr || m.wmi) return false;                // 未开 HDR / 内置 WMI 屏无可写目标
    std::wstring dev = m.gdiDev.empty() ? m.dev : m.gdiDev;
    return g_sdrTargets.find(dev) != g_sdrTargets.end();
}

int HdrWlValue(){
    if (g_sel < 0 || g_sel >= (int)g_mons.size()) return 0;
    const Mon& m = g_mons[g_sel];
    // 「基准」= 该屏的 SDR 白电平锚点（软件调光会按百分比压暗当前值，但基准不变）；
    // 锚点还读不到时才退回当前读数值
    std::wstring dev = m.gdiDev.empty() ? m.dev : m.gdiDev;
    auto it = g_sdrTargets.find(dev);
    if (it != g_sdrTargets.end() && it->second.anchorNits > 0) return it->second.anchorNits;
    return (int)(m.sdrwl * 80 / 1000);
}

int HdrWlNitsFromX(int x){
    RectF tr = SetHdrWlTrackRect();
    float x0 = tr.X + 8.f / UI_SCALE, x1 = tr.GetRight() - 8.f / UI_SCALE;
    float f = (x1 > x0) ? ((float)x - x0) / (x1 - x0) : 0.f;
    f = std::max(0.f, std::min(1.f, f));
    // 吸附到 Windows 的 4 尼特网格（与系统滑条一致，228 这类值也拖得回来）；菜单 ± 走 20 尼特
    int n = (int)HDR_WL_MIN + (int)lround(f * (HDR_WL_MAX - HDR_WL_MIN) / HDR_WL_GRID) * HDR_WL_GRID;
    return std::max((int)HDR_WL_MIN, std::min((int)HDR_WL_MAX, n));
}

// 写入系统 SDR 白电平：final=false 拖动中（不落盘），true 提交；同步刷新面板读数与设置页缓存
void ApplyHdrWl(int nits, bool final){
    if (!HdrWlEnabled()) return;
    const Mon& m = g_mons[g_sel];
    std::wstring dev = m.gdiDev.empty() ? m.dev : m.gdiDev;
    if (!SetDisplaySdrWhiteLevel(dev, nits, final)) return;
    TouchPageCache();
    if (final && g_gammaEngaged) Post(g_val);   // 软件调光接管中：按新基准重放当前百分比
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

static RectF ValueRect(float right, float top, float rowH){ return RectF(right - 64.f, MidOf(top, rowH, 28.f), 64.f, 28.f); }   // 右对齐，左侧留白不影响布局

// 日间 / 夜间（语义行 i = 2 / 3）：开始时间在行 3+2k，目标亮度在行 4+2k（k = i − 2），均为单列行
RectF  SetTimeValueRect(int i){ return ValueRect(VAL_R, SetAdvRowY(3 + 5 * (i - 2)), SET_ROW_H); }

RectF  SetTimeMinusRect(int i){ return MbHit(MB_MINUS_X, SetAdvRowY(3 + 5 * (i - 2)), SET_ROW_H); }

RectF  SetTimePlusRect(int i){ return MbHit(MB_PLUS_X, SetAdvRowY(3 + 5 * (i - 2)), SET_ROW_H); }

RectF  SetPctValueRect(int i){ return ValueRect(VAL_R, SetAdvRowY(4 + 5 * (i - 2)), SET_ROW_H); }

RectF  SetPctMinusRect(int i){ return MbHit(MB_MINUS_X, SetAdvRowY(4 + 5 * (i - 2)), SET_ROW_H); }

RectF  SetPctPlusRect(int i){ return MbHit(MB_PLUS_X, SetAdvRowY(4 + 5 * (i - 2)), SET_ROW_H); }

RectF  SetDdcValue(){ return ValueRect(C1_VAL_R0 + 8.f, SetAdvRowY(5), SET_ROW_H); }

RectF  SetDdcMinus(){ return MbHit(C1_MINUS_X0 + 8.f, SetAdvRowY(5), SET_ROW_H); }

RectF  SetDdcPlus(){ return MbHit(C1_PLUS_X0 + 8.f, SetAdvRowY(5), SET_ROW_H); }

RectF  SetStepValue(){ return ValueRect(VAL_R, SetAdvRowY(5), SET_ROW_H); }

RectF  SetStepMinus(){ return MbHit(MB_MINUS_X, SetAdvRowY(5), SET_ROW_H); }

RectF  SetStepPlus(){ return MbHit(MB_PLUS_X, SetAdvRowY(5), SET_ROW_H); }

RectF  SetIdleMinValue(){ return ValueRect(C1_VAL_R0 + 6.f, SetAdvRowY(2), SET_ROW_H); }

RectF  SetIdleMinMinus(){ return MbHit(C1_MINUS_X0 + 6.f, SetAdvRowY(2), SET_ROW_H); }

RectF  SetIdleMinPlus(){ return MbHit(C1_PLUS_X0 + 6.f, SetAdvRowY(2), SET_ROW_H); }

RectF  SetIdlePctValue(){ return ValueRect(VAL_R, SetAdvRowY(2), SET_ROW_H); }

RectF  SetIdlePctMinus(){ return MbHit(MB_MINUS_X, SetAdvRowY(2), SET_ROW_H); }

RectF  SetIdlePctPlus(){ return MbHit(MB_PLUS_X, SetAdvRowY(2), SET_ROW_H); }

// 快捷键行：左侧标签（可用 88）| 键位胶囊 184 | 10 | 「修改」胶囊 72（右对齐 SET_R）
RectF  SetEditRect(int i){ return RectF(SET_R - 72.f, MidOf(SetHkY(i), SET_ROW_H, 30.f), 72.f, 30.f); }

RectF  SetKeyRect(int i){ return RectF(SET_L + 88.f, MidOf(SetHkY(i), SET_ROW_H, 30.f), SET_R - 72.f - 10.f - SET_L - 88.f, 30.f); }

// 返回按钮：位于标题栏左侧，与标题同一垂直中线；范围限定在窗口左上可点区（x<140, y<60 逻辑）内
RectF  SetBackRect(){ return RectF(SET_M - 10.f, 8.f, 110.f, 52.f); }

RectF  SetMouseToggleRect(int i){ return RectF(SET_R - 44.f, MidOf(SetMouseRowY(i), SET_ROW_H, 24.f), 44.f, 24.f); }

RectF  SetLangRect(){ return RectF(SET_L, SetRowY(1), SET_R - SET_L, SET_ROW_H); }

RectF  SetLangValueRect(){ return RectF(SET_R - 120.f, SetRowY(1), 120.f, SET_ROW_H); }

RectF  SetFontValueRect(){ return ValueRect(VAL_R, SetRowY(2), SET_ROW_H); }

RectF  SetFontMinusRect(){ return MbHit(MB_MINUS_X, SetRowY(2), SET_ROW_H); }

RectF  SetFontPlusRect(){ return MbHit(MB_PLUS_X, SetRowY(2), SET_ROW_H); }

RectF  GithubCardRect(){ return RectF(SET_L, g_setLay.ghY, SET_R - SET_L, GH_CARD_H); }

RectF  GithubBtnRect(){ RectF c = GithubCardRect(); return RectF(c.X + (c.Width - GH_BTN_W) / 2, c.Y + 60.f, GH_BTN_W, GH_BTN_H); }

static PointF UpdateCheckCenter(){ RectF c = GithubCardRect(); return PointF(c.X + c.Width - 20.f, c.Y + GH_CARD_H - 20.f); }

RectF  UpdateCheckHitRect(){ PointF p = UpdateCheckCenter(); float h = 14.f; return RectF(p.X - h, p.Y - h, h * 2, h * 2); }

RectF  VersionHitRect(int H){
    float y = (float)H - SET_FOOT_H + 8.f / UI_SCALE;
    return RectF(SET_R - 80.f, y, 80.f, 16.f / UI_SCALE);
}

// ---- 滚动 ----
int SubContentEnd(){ return (g_page == 1) ? SettingsPageH() : CalibContentEnd(); }

float PageClipTop(){ return (g_page == 2) ? SET_VIEW_TOP + 24.f / UI_SCALE : SET_VIEW_TOP; }

int SubScrollMax(){
    float viewH = (float)PANEL_H - SET_FOOT_H - PageClipTop();   // 可视区：标题栏之下 → 状态行之上
    int maxS = (int)ceilf((float)SubContentEnd() - viewH);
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
    trackY0 = PageClipTop();
    float trackY1 = (float)PANEL_H - SET_FOOT_H - 4.f / UI_SCALE;
    viewH = trackY1 - trackY0;
    thumbH = viewH * viewH / (float)contentEnd;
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
    RoundRect(trk, RectF((float)W - 11.f, trackY0, 4.f, viewH), 2.f);
    SolidBrush tb(g_pal.pillEdge);
    g.FillPath(&tb, &trk);
    GraphicsPath th;
    RoundRect(th, RectF((float)W - 11.f, pos, 4.f, thumbH), 2.f);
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

// —— 检查更新圆环：实时层绘制 ——
// 圆环不再画进 content 缓存位图：缓存只在 TouchPageCache 时重建，16ms 定时器单纯 Invalidate
// 并不会让弧线转动（旧实现的实际表现是静止，完成后又从任意角度跳回 0°）。
// 这里统一在 DrawSettingsStatus 里每帧绘制，所有状态共用同一个圆心，避免整数字形包围盒带来 1px 位移。
static Color UpdateGold(){
    return g_dark ? Color(255, 240, 184, 94) : Color(255, 172, 124, 48);
}
static Color UpdateGoldBright(){
    return g_dark ? Color(255, 255, 217, 143) : Color(255, 200, 148, 62);
}
static Color UpdateOkColor(){
    return g_dark ? Color(255, 126, 212, 156) : Color(255, 44, 142, 88);
}
static Color UpdateFailColor(){
    return g_dark ? Color(255, 232, 152, 118) : Color(255, 194, 96, 68);
}
static Color UpdateDotColor(){
    return g_dark ? Color(255, 236, 104, 104) : Color(255, 205, 72, 72);
}

static UpdateBtnState UpdateShownState(){
    // 后台启动检测先到、设置页后打开：状态直接呈现为「有新版本」
    if (g_updateBtnState == UpdateBtnState::Idle && !g_remoteVer.empty())
        return UpdateBtnState::UpdateAvailable;
    return g_updateBtnState;
}

// 角度由时间推导；结果到达后进入二次缓出，保证减速段起点的角速度与匀速段连续
static float UpdateSpinAngle(){
    if (!g_updateSpinStart) return 0.f;
    ULONGLONG now = GetTickCount64();
    float a;
    if (g_updateSpinSettleAt && g_updateSpinStopAt > g_updateSpinSettleAt &&
        now >= g_updateSpinSettleAt) {
        float dur = (float)(g_updateSpinStopAt - g_updateSpinSettleAt);
        float f = (now >= g_updateSpinStopAt) ? 1.f
                                              : (float)(now - g_updateSpinSettleAt) / dur;
        float ease = 1.f - (1.f - f) * (1.f - f);
        a = g_updateSpinAngleAtSettle + UPDATE_SPIN_DEG_PER_MS * dur * 0.5f * ease;
    } else {
        a = UPDATE_SPIN_DEG_PER_MS * (float)(now - g_updateSpinStart);
    }
    a = fmodf(a, 360.f);
    return a < 0.f ? a + 360.f : a;
}

// 空闲 / 检测中的双弧圆环：两段 120° 弧 + 顺时针箭头，180° 旋转对称
static void DrawSpinGlyph(Graphics& g, float cx, float cy, float r, Color c, float rotDeg){
    Pen p(c, 1.5f);
    p.SetStartCap(LineCapRound);
    p.SetEndCap(LineCapRound);
    const float base[2] = { 20.f, 200.f };
    for (float b : base) {
        float st = b + rotDeg;
        g.DrawArc(&p, cx - r, cy - r, r * 2, r * 2, st, 120.f);
        float ae = (st + 120.f) * (float)PI / 180.f;       // 弧末端：沿切线指向箭头
        float px = cx + r * (float)cos(ae), py = cy + r * (float)sin(ae);
        float tx = -(float)sin(ae), ty = (float)cos(ae);
        float nx = (float)cos(ae), ny = (float)sin(ae);
        PointF tip = { px + 3.0f * tx, py + 3.0f * ty };
        PointF b1  = { px - 0.6f * tx + 1.8f * nx, py - 0.6f * ty + 1.8f * ny };
        PointF b2  = { px - 0.6f * tx - 1.8f * nx, py - 0.6f * ty - 1.8f * ny };
        PointF tri[3] = { tip, b1, b2 };
        SolidBrush bb(c);
        g.FillPolygon(&bb, tri, 3);
    }
}

static void DrawCheckGlyph(Graphics& g, float cx, float cy, Color c){
    Pen p(c, 1.8f);
    p.SetStartCap(LineCapRound);
    p.SetEndCap(LineCapRound);
    g.DrawLine(&p, cx - 4.3f, cy + 0.1f, cx - 1.3f, cy + 3.1f);
    g.DrawLine(&p, cx - 1.3f, cy + 3.1f, cx + 4.4f, cy - 3.5f);
}

static void DrawAlertGlyph(Graphics& g, float cx, float cy, Color c){
    Pen p(c, 1.8f);
    p.SetStartCap(LineCapRound);
    p.SetEndCap(LineCapRound);
    g.DrawLine(&p, cx, cy - 4.4f, cx, cy + 0.4f);
    SolidBrush b(c);
    g.FillEllipse(&b, cx - 1.05f, cy + 2.9f, 2.1f, 2.1f);
}

static void DrawUpGlyph(Graphics& g, float cx, float cy, Color c){
    Pen p(c, 1.7f);
    p.SetStartCap(LineCapRound);
    p.SetEndCap(LineCapRound);
    g.DrawLine(&p, cx, cy + 4.2f, cx, cy - 1.7f);
    PointF tri[3] = { { cx, cy - 5.0f }, { cx - 3.0f, cy - 1.7f }, { cx + 3.0f, cy - 1.7f } };
    SolidBrush b(c);
    g.FillPolygon(&b, tri, 3);
}

static void DrawUpdateBadge(Graphics& g, float cx, float cy){
    float bx = cx + 7.0f, by = cy - 7.0f, br = 3.0f;
    SolidBrush halo(g_pal.menuBg);                         // 与卡片同色的隔离环，压住圆环描边
    g.FillEllipse(&halo, bx - br - 1.3f, by - br - 1.3f, (br + 1.3f) * 2, (br + 1.3f) * 2);
    SolidBrush dot(UpdateDotColor());
    g.FillEllipse(&dot, bx - br, by - br, br * 2, br * 2);
}

static void DrawUpdateButton(Graphics& g){
    if (!(g_setFold & 8)) return;
    RectF card = GithubCardRect();
    if (card.Width <= 0.f) return;

    float top = PageClipTop();
    float bottom = (float)PANEL_H - SET_FOOT_H;
    PointF cc = UpdateCheckCenter();
    cc.Y -= (float)g_subScroll;                            // 内容层滚动后，按钮在可视区内的位置
    const float cr = 10.f;
    if (cc.Y + cr + 4.f < top || cc.Y - cr - 4.f > bottom) return;

    UpdateBtnState st = UpdateShownState();
    bool checking = (st == UpdateBtnState::Checking);
    Color icon, edge;
    if (st == UpdateBtnState::UpToDate) {
        icon = edge = UpdateOkColor();
    } else if (st == UpdateBtnState::Failed) {
        icon = edge = UpdateFailColor();
    } else if (st == UpdateBtnState::UpdateAvailable) {
        icon = edge = g_pal.prog;                          // 与卡片高亮边同源（浅色海蓝 / 深色暖琥珀）
    } else {
        icon = g_updateHover ? UpdateGoldBright() : UpdateGold();
        edge = icon;
        if (!g_updateHover && !checking)
            edge = Color(210, icon.GetR(), icon.GetG(), icon.GetB());
    }

    Color fill = (g_updateHover || checking) ? g_pal.pillHover : g_pal.pill;
    if (st == UpdateBtnState::UpToDate || st == UpdateBtnState::Failed)
        fill = MixC(fill, icon, 0.10f);

    GraphicsState gs = g.Save();
    g.SetClip(RectF(0.f, top, (float)PANEL_W, bottom - top));
    g.SetSmoothingMode(SmoothingModeAntiAlias);

    GraphicsPath circ;
    circ.AddEllipse(cc.X - cr, cc.Y - cr, cr * 2, cr * 2);
    SolidBrush fb(fill);
    g.FillPath(&fb, &circ);
    Pen ep(edge, checking ? 1.4f : 1.f);
    g.DrawPath(&ep, &circ);

    switch (st) {
    case UpdateBtnState::Checking:
        DrawSpinGlyph(g, cc.X, cc.Y, 5.7f, icon, UpdateSpinAngle());
        break;
    case UpdateBtnState::UpToDate:
        DrawCheckGlyph(g, cc.X, cc.Y, icon);
        break;
    case UpdateBtnState::UpdateAvailable:
        DrawUpGlyph(g, cc.X, cc.Y, icon);
        DrawUpdateBadge(g, cc.X, cc.Y);
        break;
    case UpdateBtnState::Failed:
        DrawAlertGlyph(g, cc.X, cc.Y, icon);
        break;
    case UpdateBtnState::Idle:
    default:
        DrawSpinGlyph(g, cc.X, cc.Y, 5.7f, icon, 0.f);
        break;
    }
    g.Restore(gs);
}

void DrawGithubCard(Graphics& g){
    RectF card = GithubCardRect();
    GraphicsPath cp;
    RoundRect(cp, card, 11.f);
    bool upd = !g_remoteVer.empty();       // 仅在发现新版本时切换卡片态
    Color edge = upd ? g_pal.prog : g_pal.pillEdge;
    if (upd) edge = Color(170, edge.GetR(), edge.GetG(), edge.GetB());  // 柔和海蓝 / 暖琥珀

    SolidBrush cbg(g_pal.menuBg);
    g.FillPath(&cbg, &cp);
    Pen ce(edge, upd ? 1.5f : 1.f);
    g.DrawPath(&ce, &cp);

    wchar_t title[96] = {}, desc[160] = {};
    const wchar_t* t = tr(S_GHTITLE);
    const wchar_t* d = tr(S_GHDESC);
    const wchar_t* b = tr(S_GHSTAR);
    if (upd) {
        swprintf(title, 96, tr(S_UPDATETITLE), g_remoteVer.c_str());
        swprintf(desc, 160, tr(S_UPDATEDESC), APP_VERSION);
        t = title; d = desc; b = tr(S_UPDATEBTN);
    }

    SolidBrush tb(upd ? edge : CItem()), sb(CAux());
    Font ft(SET_FONT_L, SFS(13.f), FontStyleRegular, UnitPixel);
    Font fd(SET_FONT_L, SFS(11.f), FontStyleRegular, UnitPixel);
    DrawGitHubMark(g, card.X + 30, card.Y + 26, 13.f, upd ? edge : CItem());
    g.DrawString(t, -1, &ft, PointF(card.X + 54, card.Y + 16), &tb);
    g.DrawString(d, -1, &fd, PointF(card.X + 54, card.Y + 37), &sb);

    RectF btn = GithubBtnRect();
    GraphicsPath bp;
    RoundRect(bp, btn, btn.Height / 2.f);
    SolidBrush bb(g_ghHover ? g_pal.pillHover : g_pal.pill);
    g.FillPath(&bb, &bp);
    Pen be(edge, upd ? 1.2f : 1.f);
    g.DrawPath(&be, &bp);

    Font fb(SET_FONT_L, SFS(13.f), FontStyleRegular, UnitPixel);
    RectF tm;
    g.MeasureString(b, -1, &fb, PointF(0, 0), &tm);
    float markX = btn.X + (btn.Width - (18.f + 6.f + tm.Width)) / 2.f + 9.f;
    DrawGitHubMark(g, markX, btn.Y + btn.Height / 2.f, 8.f, upd ? edge : CItem());
    StringFormat cen;
    cen.SetAlignment(StringAlignmentNear);
    cen.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(b, -1, &fb,
                 RectF(markX + 15.f, btn.Y, btn.Width, btn.Height), &cen, &tb);
}

void DrawSubPageCard(Graphics& g, int W, int H){
    // 与主面板同一函数：平坦哑光底色 + 四角圆角 + 1px 淡轮廓，无枕形内阴影 / 高光弧度
    FillPanelCard(g, W, H);
}

// 顶部标题栏（高 40）：左侧「← 返回」13px，标题 15px SemiBold 水平居中，两者垂直中线对齐
static void DrawTitleBar(Graphics& g, int W, int titleId){
    Font ft(SET_FONT_L, SFS(15.f), FontStyleBold, UnitPixel);
    Font fb(SET_FONT_L, SFS(13.f), FontStyleRegular, UnitPixel);
    SolidBrush ib(CItem()), ab(CAux());
    StringFormat cen, lft;
    cen.SetAlignment(StringAlignmentCenter);
    cen.SetLineAlignment(StringAlignmentCenter);
    lft.SetLineAlignment(StringAlignmentCenter);
    RectF bar(0.f, SET_TITLE_TOP, (float)W, SET_TITLE_H);
    g.DrawString(tr(S_BACK), -1, &fb, RectF(SET_L, bar.Y, 150.f, bar.Height), &lft, &ab);
    g.DrawString(tr(titleId), -1, &ft, bar, &cen, &ib);
}

void DrawSettingsChrome(Graphics& g, int W, int /*H*/){
    DrawTitleBar(g, W, S_SETTINGS);
}

void DrawSettingsContent(Graphics& g, int /*W*/, int /*H*/){
    SolidBrush tb(CItem()), sb(CAux());
    SolidBrush acc(g_dark ? g_pal.prog : g_pal.progDot);
    SolidBrush unboundBrush(g_pal.sub);
    Font fGrp(SET_FONT_L, SFS(11.5f), FontStyleBold, UnitPixel);
    Font fItem(SET_FONT_L, SFS(13.f), FontStyleRegular, UnitPixel);
    Font fSub(SET_FONT_L, SFS(11.f), FontStyleRegular, UnitPixel);

    // 文字统一：不换行，超出可用宽度以省略号截断（不会压到右侧控件或溢出面板）
    StringFormat lft;
    lft.SetLineAlignment(StringAlignmentCenter);
    lft.SetFormatFlags(StringFormatFlagsNoWrap);
    lft.SetTrimming(StringTrimmingEllipsisCharacter);
    StringFormat rgt(&lft);
    rgt.SetAlignment(StringAlignmentFar);
    StringFormat cen(&lft);
    cen.SetAlignment(StringAlignmentCenter);
    StringFormat top(&lft);
    top.SetLineAlignment(StringAlignmentNear);       // 分组标题：按文字行顶对齐

    // 标签：从 x 起左对齐，可用宽度止于 limit（超出以省略号截断，绝不压到右侧控件）
    auto label = [&](const wchar_t* s, float x, float y, float h, float limit, SolidBrush& b) {
        g.DrawString(s, -1, &fItem, RectF(x, y, std::max(0.f, limit - x), h), &lft, &b);
    };
    // 两列并排的行：左列标签（可用宽度随该行控件组右移量同步）+ 右列标签（固定宽度）
    auto twoColLabels = [&](const wchar_t* l1, const wchar_t* l2, float y, float c1ValRight, float c2X, float slack) {
        label(l1, SET_L, y, SET_ROW_H, c1ValRight - slack, tb);
        label(l2, c2X, y, SET_ROW_H, c2X + COL2_LABEL_W, sb);
    };

    RefreshSetLayout();
    // 分组标题（按组 ID）：通用 / 全局快捷键 / 鼠标与键盘 / 关于 / 亮度与显示；chevron 指示展开态
    static const int setTitles[5] = { S_GENERAL, S_HOTKEYS, S_MOUSESET, S_ABOUT, S_DISPLAYADV };
    for (int gi = 0; gi < 5; ++gi) {
        if (g_setHeaderHover == gi) {
            GraphicsPath hp;
            RoundRect(hp, SetHeaderRect(gi), 8.f);
            SolidBrush hb(g_pal.menuHover);
            g.FillPath(&hb, &hp);
        }
        g.DrawString(tr(setTitles[gi]), -1, &fGrp,
                     RectF(SET_L, g_setLay.hdrY[gi], SET_R - SET_L - 24.f, SET_HH), &top, &sb);
        if (gi == 3 && !g_remoteVer.empty()) {   // 关于：折叠时也用红点 + 小字提示有新版本
            wchar_t hint[64];
            swprintf(hint, 64, tr(S_UPDATEHINT), g_remoteVer.c_str());
            float cy = g_setLay.hdrY[gi] + SET_HH * 0.5f;
            SolidBrush hintBrush(g_pal.danger);
            g.FillEllipse(&hintBrush, SET_L + 32.f, cy - 3.f, 6.f, 6.f);
            Font fHint(SET_FONT_L, SFS(11.f), FontStyleRegular, UnitPixel);
            g.DrawString(hint, -1, &fHint,
                         RectF(SET_L + 44.f, g_setLay.hdrY[gi], SET_R - SET_L - 68.f, SET_HH), &top, &hintBrush);
        }
        DrawChevron(g, SET_R - 9.f, g_setLay.hdrY[gi] + SET_HH * 0.5f, (g_setFold & (1 << gi)) != 0, g_pal.sub);
    }

    // 折叠分组之间的 1px 通栏极细水平分割线：仅在相邻组间绘制（首个组上方不画、末组底不画）。
    // 关抗锯齿 + 对齐整数像素边界 + 1 物理像素线宽，保证锐利不发虚；颜色随主题自适应。
    {
        SmoothingMode oldSm = g.GetSmoothingMode();
        g.SetSmoothingMode(SmoothingModeNone);
        float kk = g_dpi / 96.0f * UI_SCALE;                 // 内容层逻辑→设备缩放（与 PresentPanel 一致）
        Color lc = g_dark ? Color(80, 255, 255, 255) : Color(255, 198, 208, 220);
        float heads[5];
        for (int gi = 0; gi < 5; ++gi) heads[gi] = g_setLay.hdrY[gi];
        std::sort(heads, heads + 5);
        for (int i = 1; i < 5; ++i) {                       // i=0 是首组，上方不画
            float yTopL = heads[i] - 6.f / UI_SCALE;         // 该组标题的可视顶边（与悬停高亮上缘对齐）
            int yDev = (int)lroundf(yTopL * kk);
            float yL = (yDev + 0.5f) / kk;                  // 半像素中心 → 1px 实心行
            Pen p(lc, 1.0f / kk);                           // 1 物理像素
            g.DrawLine(&p, PointF(SET_M, yL), PointF(SET_R, yL));
        }
        g.SetSmoothingMode(oldSm);
    }

    wchar_t buf[32];
    if (g_setFold & 1) {   // 通用：开机自启 / 语言 / 字体大小 / 任务栏数值贴片
        label(tr(S_AUTOSTART), SET_L, SetRowY(0), SET_ROW_H, SET_R - 44.f - 12.f, tb);
        ToggleTrack(g, SetToggleRect(0).X, SetToggleRect(0).Y, g_cfgStart != 0, g_dark);

        // 语言（点击整行循环 跟随系统 → 中文 → English）
        label(tr(S_LANG), SET_L, SetRowY(1), SET_ROW_H, SET_R - 120.f - 12.f, tb);
        const wchar_t* lv = (g_langPref == 0) ? tr(S_FOLL) : (g_langPref == 1) ? L"中文" : L"English";
        g.DrawString(lv, -1, &fItem, SetLangValueRect(), &rgt, &tb);

        // 字体大小（90–110%，步进 10%）
        swprintf(buf, 32, L"%d%%", g_fontPct);
        label(tr(S_FONTS), SET_L, SetRowY(2), SET_ROW_H, SetFontMinusRect().X - 12.f, tb);
        g.DrawString(buf, -1, &fItem, SetFontValueRect(), &rgt, &tb);
        MiniAt(g, SetFontMinusRect(), false);
        MiniAt(g, SetFontPlusRect(), true);

        // 任务栏数值贴片
        label(tr(S_BADGE), SET_L, SetRowY(3), SET_ROW_H, SET_R - 44.f - 12.f, tb);
        ToggleTrack(g, SetToggleRect(3).X, SetToggleRect(3).Y, g_cfgBadge != 0, g_dark);
    }

    if (g_setFold & 16) {  // 亮度与显示：定时亮度 / 智能降暗 / 硬件与兼容
        auto sub = [&](int sec, int id) {   // 子区标题（辅助说明层级）
            g.DrawString(tr(id), -1, &fSub, RectF(SET_L, SetSecY(sec), SET_R - SET_L, SEC_H), &lft, &sb);
        };

        // —— 定时亮度 ——
        sub(0, S_SEC_SCHED);
        label(tr(S_AUTOBR), SET_L, SetAdvRowY(0), SET_ROW_H, SET_R - 44.f - 12.f, tb);
        ToggleTrack(g, SetAdvToggleRect(0).X, SetAdvToggleRect(0).Y, g_cfgAuto != 0, g_dark);

        for (int i = 2; i <= 3; ++i) {   // 日间 / 夜间：开始时间一行、目标亮度一行（均为单列）
            float yt = SetAdvRowY(3 + 5 * (i - 2)), yp = SetAdvRowY(4 + 5 * (i - 2));
            swprintf(buf, 32, L"%02d:00", i == 2 ? g_cfgStartH : g_cfgEndH);
            wchar_t pb[16];
            swprintf(pb, 16, L"%d%%", i == 2 ? g_dayPct : g_nightPct);
            label(i == 2 ? tr(S_STARTH) : tr(S_ENDH), SET_L, yt, SET_ROW_H, SetTimeMinusRect(i).X - 12.f, tb);
            label(i == 2 ? tr(S_DAYBR) : tr(S_NIGHTBR), SET_L, yp, SET_ROW_H, SetPctMinusRect(i).X - 12.f, tb);
            g.DrawString(buf, -1, &fItem, SetTimeValueRect(i), &rgt, &tb);
            MiniAt(g, SetTimeMinusRect(i), false);
            MiniAt(g, SetTimePlusRect(i), true);

            g.DrawString(pb, -1, &fItem, SetPctValueRect(i), &rgt, &tb);
            MiniAt(g, SetPctMinusRect(i), false);
            MiniAt(g, SetPctPlusRect(i), true);
        }

        // —— 智能降暗 ——
        sub(1, S_SEC_DIM);
        label(tr(S_IDLEDIM), SET_L, SetAdvRowY(1), SET_ROW_H, SET_R - 44.f - 12.f, tb);
        ToggleTrack(g, SetAdvToggleRect(1).X, SetAdvToggleRect(1).Y, g_idleDim != 0, g_dark);

        // 左 降暗时间 / 右 降暗至，两列同排
        wchar_t pb[16];
        swprintf(buf, 32, g_lang == 2 ? L"%d min" : L"%d 分", g_idleDimMin);
        swprintf(pb, 16, L"%d%%", g_idleDimPct);
        twoColLabels(tr(S_IDLEDIMT), tr(S_IDLEDIMP), SetAdvRowY(2), SetIdleMinValue().GetRight(), C2_L0 + 6.f,
                     COL1_LABEL_SLACK + 2.f);
        g.DrawString(buf, -1, &fItem, SetIdleMinValue(), &rgt, &tb);
        MiniAt(g, SetIdleMinMinus(), false);
        MiniAt(g, SetIdleMinPlus(), true);
        g.DrawString(pb, -1, &fItem, SetIdlePctValue(), &rgt, &tb);
        MiniAt(g, SetIdlePctMinus(), false);
        MiniAt(g, SetIdlePctPlus(), true);

        // —— 硬件与兼容 ——
        sub(2, S_SEC_HW);

        // 调光方式：三态值胶囊 + 动态副标题（说明项 48：主文字 + 副标题）
        {
            float y = SetAdvRowY(6);
            RectF vr = SetGammaValueRect();
            label(tr(S_GAMMA), SET_L, y, SET_MAIN_H, vr.X - 12.f, tb);
            GraphicsPath vp;
            RoundRect(vp, vr, 14.f);
            SolidBrush vb(g_pal.pill);
            g.FillPath(&vb, &vp);
            Pen vpen(g_pal.pillEdge, 1.f);
            g.DrawPath(&vpen, &vp);
            const wchar_t* gv = (g_gammaDim == 0) ? tr(S_GM_OFF)
                              : (g_gammaDim == 2) ? tr(S_GM_AUTO) : tr(S_GM_ALWAYS);
            g.DrawString(gv, -1, &fItem, vr, &cen, &tb);
            const wchar_t* gh = (g_gammaDim == 0) ? tr(S_GM_HINT_HW)
                              : (g_gammaDim == 2) ? tr(S_GM_HINT_AUTO) : tr(S_GM_HINT_SOFT);
            // 副标题占行的下半区：右侧胶囊/开关都对齐在主文字行（上半区），副标题可用整行宽度
            g.DrawString(gh, -1, &fSub, RectF(SET_L, y + SET_MAIN_H, SET_R - SET_L, SET_ROW2_H - SET_MAIN_H), &lft, &sb);
        }

        // 系统 HDR 内容亮度：滑块（80–480 nit）。仅选中屏开启 HDR 时可调，否则置灰提示
        {
            float y = SetAdvRowY(10);
            bool  en = HdrWlEnabled();
            int   nits = g_hdrWlDrag ? g_hdrWlDragNits : HdrWlValue();
            label(tr(S_HDRWL), SET_L, y, 26.f / UI_SCALE, SET_R - 130.f, en ? tb : sb);
            wchar_t nb[24];
            if (en) swprintf(nb, 24, L"%d nit", nits);
            else    wcscpy(nb, L"—");
            g.DrawString(nb, -1, &fItem, RectF(SET_R - 120.f, y, 120.f, 26.f / UI_SCALE), &rgt, en ? &tb : &sb);

            RectF tkr = SetHdrWlTrackRect();
            float cy = tkr.Y + tkr.Height / 2.f;
            float th = 4.f / UI_SCALE;
            float x0 = tkr.X + 8.f / UI_SCALE, x1 = tkr.GetRight() - 8.f / UI_SCALE;
            GraphicsPath bt;
            RoundRect(bt, RectF(x0, cy - th / 2, x1 - x0, th), th / 2);
            SolidBrush bbg(en ? g_pal.track : MixC(g_pal.track, g_pal.bg2, 0.55f));
            g.FillPath(&bbg, &bt);
            if (en) {
                float f = std::max(0.f, std::min(1.f, (float)(nits - HDR_WL_MIN) / (HDR_WL_MAX - HDR_WL_MIN)));
                float kx = x0 + (x1 - x0) * f;
                Color ac = g_pal.prog;                       // 浅色深海蓝 / 深色暖金（与进度弧同源）
                GraphicsPath ft;
                RoundRect(ft, RectF(x0, cy - th / 2, kx - x0, th), th / 2);
                SolidBrush fb(ac);
                g.FillPath(&fb, &ft);
                // 滑钮：小新拟物圆（落影 + 白面 + 1px 描边）
                float kr = 8.f / UI_SCALE;
                RectF kn(kx - kr, cy - kr, kr * 2, kr * 2);
                DrawNeumorphicShadow(g, kn, kr, 0.8f, 1.4f, 3.5f, g_neu.shadow, 5);
                SolidBrush kb(g_dark ? MixC(g_neu.bgBase, Color(255, 255, 255, 255), 0.10f)
                                     : Color(255, 255, 255, 255));
                g.FillEllipse(&kb, kn);
                Pen ke(g_pal.pillEdge, 1.f);
                g.DrawEllipse(&ke, kn.X + 0.5f, kn.Y + 0.5f, kn.Width - 1.f, kn.Height - 1.f);
            }
            g.DrawString(en ? tr(S_HDRWL_HINT) : tr(S_HDRWL_OFF), -1, &fSub,
                         RectF(SET_L, y + 44.f / UI_SCALE, SET_R - SET_L, 18.f / UI_SCALE), &lft, &sb);
        }

        // DDC 间隔 / 调节步进
        wchar_t sb2[16];
        swprintf(buf, 32, L"%d ms", g_cfgDelay);
        swprintf(sb2, 16, L"%d", g_step);
        twoColLabels(tr(S_DDC), tr(S_STEP), SetAdvRowY(5), SetDdcValue().GetRight(), C2_L0 + 8.f, COL1_LABEL_SLACK);
        g.DrawString(buf, -1, &fItem, SetDdcValue(), &rgt, &tb);
        MiniAt(g, SetDdcMinus(), false);
        MiniAt(g, SetDdcPlus(), true);
        g.DrawString(sb2, -1, &fItem, SetStepValue(), &rgt, &tb);
        MiniAt(g, SetStepMinus(), false);
        MiniAt(g, SetStepPlus(), true);

        // 硬件熄屏 + 风险提示（默认关，说明项 48）
        {
            float y = SetAdvRowY(7);
            RectF tg = SetAdvToggleRect(7);
            label(tr(S_DDCKILL), SET_L, y, SET_MAIN_H, tg.X - 12.f, tb);
            ToggleTrack(g, tg.X, tg.Y, g_ddcOff != 0, g_dark);
            g.DrawString(tr(S_KILLWARN_SMALL), -1, &fSub,
                         RectF(SET_L, y + SET_MAIN_H, SET_R - SET_L, SET_ROW2_H - SET_MAIN_H), &lft, &sb);
        }
    }

    if (g_setFold & 2) {   // 全局快捷键
        for (int i = 0; i < 3; ++i) {
            RectF kr = SetKeyRect(i), er = SetEditRect(i);
            label(i == 0 ? tr(S_UP) : i == 1 ? tr(S_DOWN) : tr(S_SHOWPILL), SET_L, SetHkY(i), SET_ROW_H, kr.X - 12.f, tb);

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
            SolidBrush& tc = (g_capSlot == i + 1) ? acc : (hv == 0 ? unboundBrush : tb);
            g.DrawString(txt.c_str(), -1, &fItem, kr, &cen, &tc);

            GraphicsPath ep;
            RoundRect(ep, er, 15.f);
            SolidBrush eb(g_pal.pill);
            g.FillPath(&eb, &ep);
            Pen epn(g_pal.pillEdge, 1.f);
            g.DrawPath(&epn, &ep);
            g.DrawString(g_capSlot == i + 1 ? tr(S_CANCEL) : tr(S_MODIFY), -1, &fItem, er, &cen, &tb);
        }
    }

    if (g_setFold & 4) {   // 鼠标与键盘：三个开关
        static const int ids[3] = { S_WHEELTRAY, S_WHEELPANEL, S_KEYBRIGHT };
        for (int i = 0; i < 3; ++i)
            label(tr(ids[i]), SET_L, SetMouseRowY(i), SET_ROW_H, SET_R - 44.f - 12.f, tb);
        ToggleTrack(g, SetMouseToggleRect(0).X, SetMouseToggleRect(0).Y, g_wheelTray != 0, g_dark);
        ToggleTrack(g, SetMouseToggleRect(1).X, SetMouseToggleRect(1).Y, g_wheelPanel != 0, g_dark);
        ToggleTrack(g, SetMouseToggleRect(2).X, SetMouseToggleRect(2).Y, g_keyBright != 0, g_dark);
    }

    if (g_setFold & 8) {   // 关于：GitHub 卡片（仅展开时显示，点击按钮打开项目主页）
        DrawGithubCard(g);
    }
}

void DrawSettingsStatus(Graphics& g, int /*W*/, int H){
    Font fs(SET_FONT_L, SFS(11.f), FontStyleRegular, UnitPixel);
    SolidBrush sb(CAux());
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
    // 状态行：底边距 16，文字行高 16，与可滚动内容区之间留 8
    float y = (float)H - SET_FOOT_H + 8.f / UI_SCALE, h = 16.f / UI_SCALE;
    StringFormat lft, rgt(&lft);
    lft.SetLineAlignment(StringAlignmentCenter);
    lft.SetFormatFlags(StringFormatFlagsNoWrap);
    lft.SetTrimming(StringTrimmingEllipsisCharacter);
    rgt.SetAlignment(StringAlignmentFar);
    g.DrawString(msg, -1, &fs, RectF(SET_L, y, SET_R - SET_L - 90.f, h), &lft, msgBrush);
    wchar_t vb[32];
    swprintf(vb, 32, L"v%ls", APP_VERSION);
    g.DrawString(vb, -1, &fs, VersionHitRect(H), &rgt, &sb);
    DrawUpdateButton(g);          // 实时层：旋转/结果态不受内容缓存重建时机影响
}

// ---- 校准页（单屏偏移）：沿用设置页同一套外边距 / 行高 / 字体层级 ----
static const float CAL_TOP = SET_VIEW_TOP + 28.f / UI_SCALE;   // 说明行（68）之下 28
// 行距比设置页略放宽，给行间 1px 分割线留出上下呼吸空间（与右键菜单/下拉列表的分区语言一致）
static const float CAL_PITCH = SET_ROW + 8.f / UI_SCALE;

float CalRowY(int i){ return CAL_TOP + i * CAL_PITCH; }

RectF  CalMinusRect(int i){ return MbHit(MB_MINUS_X, CalRowY(i), SET_ROW_H); }

RectF  CalPlusRect(int i){ return MbHit(MB_PLUS_X, CalRowY(i), SET_ROW_H); }

RectF  CalResetRect(){ return RectF(SET_L, MidOf(CalRowY((int)g_mons.size()), SET_ROW_H, 30.f), 130.f, 30.f); }

int  CalibContentEnd(){
    return (int)ceilf(CalRowY((int)g_mons.size()) + SET_ROW_H + SET_BOT_M);
}

void DrawCalibChrome(Graphics& g, int W, int /*H*/){
    DrawTitleBar(g, W, S_OFFPG);
    Font fs(SET_FONT_L, SFS(11.f), FontStyleRegular, UnitPixel);
    SolidBrush sb(CAux());
    StringFormat cen;
    cen.SetAlignment(StringAlignmentCenter);
    cen.SetLineAlignment(StringAlignmentCenter);
    cen.SetFormatFlags(StringFormatFlagsNoWrap);
    g.DrawString(tr(S_OFFHINT), -1, &fs, RectF(SET_L, SET_VIEW_TOP, SET_R - SET_L, 20.f / UI_SCALE), &cen, &sb);
}

void DrawCalibContent(Graphics& g, int /*W*/, int /*H*/){
    SolidBrush tb(CItem()), sb(CAux());
    SolidBrush acc(g_dark ? g_pal.prog : g_pal.progDot);
    Font fItem(SET_FONT_L, SFS(13.f), FontStyleRegular, UnitPixel);

    StringFormat lft;
    lft.SetLineAlignment(StringAlignmentCenter);
    lft.SetFormatFlags(StringFormatFlagsNoWrap);
    lft.SetTrimming(StringTrimmingEllipsisCharacter);
    StringFormat rgt(&lft);
    rgt.SetAlignment(StringAlignmentFar);
    StringFormat cen(&lft);
    cen.SetAlignment(StringAlignmentCenter);

    for (int i = 0; i < (int)g_mons.size(); ++i) {
        float y = CalRowY(i);
        RectF mr = CalMinusRect(i), pr = CalPlusRect(i);
        RectF val = ValueRect(VAL_R, y, SET_ROW_H);
        g.DrawString(DisplayName(g_mons[i]).c_str(), -1, &fItem, RectF(SET_L, y, val.X - 12.f - SET_L, SET_ROW_H), &lft, &tb);

        MiniAt(g, mr, false);
        MiniAt(g, pr, true);

        wchar_t vb[12];
        int off = g_mons[i].off;
        if (off > 0) swprintf(vb, 12, L"+%d", off);
        else swprintf(vb, 12, L"%d", off);
        SolidBrush& vbr = off ? acc : sb;
        g.DrawString(vb, -1, &fItem, val, &rgt, &vbr);
    }

    // 行间 1px 柔和水平分割线：与右键菜单 / 下拉列表同一套分区语言，左右按文字/控件对齐留白
    Color dcol = g_dark ? Color(58, 255, 255, 255) : Color(46, 120, 150, 185);
    Pen divp(dcol, 1.f);
    float half = (CAL_PITCH - SET_ROW_H) * 0.5f;
    g.DrawLine(&divp, PointF(SET_L, CAL_TOP - half), PointF(SET_R, CAL_TOP - half));   // 说明行 / 列表之间
    for (int i = 1; i < (int)g_mons.size(); ++i) {
        float dy = CalRowY(i) - half;
        g.DrawLine(&divp, PointF(SET_L, dy), PointF(SET_R, dy));
    }

    GraphicsPath rp;
    RoundRect(rp, CalResetRect(), 15.f);
    SolidBrush rb(g_pal.pill);
    g.FillPath(&rb, &rp);
    Pen border(g_pal.pillEdge, 1.f);
    g.DrawPath(&border, &rp);
    g.DrawString(tr(S_OFFRESET), -1, &fItem, CalResetRect(), &cen, &tb);
}
