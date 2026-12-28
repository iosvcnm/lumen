// lumen rename — 显示器名称「原地内联编辑」
// 一个贴合下拉列表对应行矩形的轻量 WS_POPUP 窗：圆角描边背景（对齐下拉高亮行配色）
// + 单个无边框原生 EDIT（保证中文 IME）。无标题、无按钮：
//   Enter / 失焦(WM_KILLFOCUS) = 提交保存并关闭；Esc = 取消。
// 落盘不在这里做：本编辑框只负责拿到用户输入，由调用方按 m.key 读写注册表，
// 避免模态消息循环期间显示器列表被重扫替换导致引用/索引悬空。
#include "lumen.h"

static HWND    s_dlg = nullptr;
static HWND    s_edit = nullptr;
static WNDPROC s_editOld = nullptr;
static HFONT   s_font = nullptr;    // 输入框字体（与下拉行一致）
static HBRUSH  s_field = nullptr;   // EDIT 背景刷（= 下拉高亮行颜色）
static int     s_W = 0, s_H = 0;    // 客户区尺寸（像素，等于目标行矩形）
static bool    s_done = false;
static bool    s_confirmed = false;
static std::wstring  s_cur;         // 预填的当前显示名
static std::wstring* s_out = nullptr;
static HHOOK   s_mouseHook = nullptr;   // 仅重命名期间临时挂钩：点编辑框外任意处即提交关闭

static int Px(int v) { return MulDiv(v, g_dpi, 96); }
static COLORREF ToRef(const Color& c) { return RGB(c.GetR(), c.GetG(), c.GetB()); }

static void AddRound(GraphicsPath& p, RectF r, REAL rad) {
    REAL d = rad * 2.f;
    p.AddArc(r.X, r.Y, d, d, 180.f, 90.f);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270.f, 90.f);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.f, 90.f);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90.f, 90.f);
    p.CloseFigure();
}

static void FinishOK() {
    if (s_done) return;                       // 重入保护：Enter 与失焦可能都触发
    wchar_t buf[256] = {};
    if (s_edit) GetWindowTextW(s_edit, buf, 256);
    if (s_out) *s_out = buf;
    s_confirmed = true;
    s_done = true;
}
static void FinishCancel() {
    if (s_done) return;
    s_confirmed = false;
    s_done = true;
}

// EDIT 子类化：Enter=提交、Esc=取消、失焦=提交（点编辑框外部即保存）
static LRESULT CALLBACK EditProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_CONTEXTMENU) return 0;      // 屏蔽 EDIT 的系统右键菜单（剪切/复制/粘贴/全选），保留 Ctrl+C/V/Z/A 快捷键
    if (m == WM_KEYDOWN) {
        if (w == VK_RETURN) { FinishOK(); return 0; }
        if (w == VK_ESCAPE) { FinishCancel(); return 0; }
    } else if (m == WM_KILLFOCUS) {
        // 只有焦点真正跑到本弹窗以外（点到别处）才提交；激活过程中焦点在本弹窗内部转移不提交。
        HWND nf = (HWND)w;
        if (nf != s_dlg && !(s_dlg && IsChild(s_dlg, nf))) FinishOK();
    }
    return CallWindowProcW(s_editOld, h, m, w, l);
}

// 低层鼠标钩子：重命名期间只要在编辑框矩形外按下鼠标（面板其它地方 / 桌面 / 其它程序）就提交关闭。
// 用钩子而不是依赖失焦，是因为 owner 被禁用时点击面板不会触发焦点变化，编辑框会一直开着。
static LRESULT CALLBACK RenameMouseHook(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && (wp == WM_LBUTTONDOWN || wp == WM_RBUTTONDOWN || wp == WM_MBUTTONDOWN)) {
        MSLLHOOKSTRUCT* ms = (MSLLHOOKSTRUCT*)lp;
        RECT r{};
        bool inside = false;
        if (s_dlg && GetWindowRect(s_dlg, &r))
            inside = (ms->pt.x >= r.left && ms->pt.x < r.right && ms->pt.y >= r.top && ms->pt.y < r.bottom);
        if (!inside) FinishOK();
    }
    return CallNextHookEx(s_mouseHook, code, wp, lp);
}

static void PaintDlg(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    Graphics g(hdc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    // 圆角描边背景：填充色用下拉列表高亮行配色，与选中行视觉一致
    GraphicsPath card;
    AddRound(card, RectF(0.5f, 0.5f, (REAL)s_W - 1.f, (REAL)s_H - 1.f), (REAL)Px(10));
    SolidBrush bg(g_pal.menuHover);
    g.FillPath(&bg, &card);
    Pen be(g_pal.pillEdge, 1.f);
    g.DrawPath(&be, &card);
    EndPaint(hwnd, &ps);
}

static LRESULT CALLBACK RenameProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        int fh = (int)(FS(13.f) + 0.5f);          // 字号与下拉行文字一致（行用 FS(13)）
        if (fh <= 0) fh = Px(13);
        s_font  = CreateFontW(-fh, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                              OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
        s_field = CreateSolidBrush(ToRef(g_pal.menuHover));
        int padX = Px(9), padY = Px(3);
        s_edit = CreateWindowExW(0, L"EDIT", s_cur.c_str(),
                                 WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_LEFT,
                                 padX, padY, s_W - 2 * padX, s_H - 2 * padY,
                                 hwnd, (HMENU)(INT_PTR)1, GetModuleHandleW(nullptr), nullptr);
        if (s_edit) {
            SendMessageW(s_edit, WM_SETFONT, (WPARAM)s_font, TRUE);
            SendMessageW(s_edit, EM_SETLIMITTEXT, (WPARAM)kNameMax, 0);
            SendMessageW(s_edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELONG(padX, padX));
            s_editOld = (WNDPROC)SetWindowLongPtrW(s_edit, GWLP_WNDPROC, (LONG_PTR)EditProc);
            SetFocus(s_edit);
            SendMessageW(s_edit, EM_SETSEL, 0, -1);   // 全选，打开即可直接打字替换
        }
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: PaintDlg(hwnd); return 0;
    case WM_CTLCOLOREDIT: {
        HDC dc = (HDC)wp;
        SetTextColor(dc, ToRef(g_pal.text));      // 前景与下拉行文字一致
        SetBkColor(dc, ToRef(g_pal.menuHover));   // 背景与高亮行一致
        return (LRESULT)s_field;
    }
    case WM_CLOSE:
        FinishCancel();
        return 0;
    case WM_DESTROY:
        if (s_font)  { DeleteObject(s_font);  s_font = nullptr; }
        if (s_field) { DeleteObject(s_field); s_field = nullptr; }
        s_edit = nullptr;
        s_editOld = nullptr;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool ShowRenameDialog(HWND owner, const RECT& rowScreen, const std::wstring& origName,
                      const std::wstring& curDisplay, std::wstring& outResult) {
    static bool reg = false;
    if (!reg) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = RenameProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
        wc.lpszClassName = L"LumenRename";
        RegisterClassExW(&wc);
        reg = true;
    }

    (void)origName;                              // 原始名由调用方判断「是否等于原名→恢复默认」
    s_cur = curDisplay;
    s_out = &outResult;
    s_done = false;
    s_confirmed = false;
    s_W = rowScreen.right - rowScreen.left;
    s_H = rowScreen.bottom - rowScreen.top;
    if (s_W <= 0 || s_H <= 0) { s_out = nullptr; return false; }

    s_dlg = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"LumenRename", L"",
                            WS_POPUP, rowScreen.left, rowScreen.top, s_W, s_H, owner, nullptr,
                            GetModuleHandleW(nullptr), nullptr);
    if (!s_dlg) { s_out = nullptr; return false; }

    // 禁用 owner：保证编辑框稳定持有焦点，避免弹出瞬间主面板抢回激活导致编辑框立即失焦关闭。
    // （点编辑框以外的「其它程序/桌面」仍会通过下面的 WM_ACTIVATE 自动提交关闭。）
    if (owner) EnableWindow(owner, FALSE);
    ShowWindow(s_dlg, SW_SHOW);
    SetForegroundWindow(s_dlg);          // 注意：不能用 ForceForeground——它会对顶层窗 SetFocus，把焦点从 EDIT 抢走
    if (s_edit) SetFocus(s_edit);
    s_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, RenameMouseHook, GetModuleHandleW(nullptr), 0);

    MSG m;
    while (!s_done && GetMessageW(&m, nullptr, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }

    if (s_mouseHook) { UnhookWindowsHookEx(s_mouseHook); s_mouseHook = nullptr; }
    // 先恢复 owner（否则焦点会跳到别的窗口），再销毁编辑框
    if (owner) EnableWindow(owner, TRUE);
    if (s_dlg) { DestroyWindow(s_dlg); s_dlg = nullptr; }
    s_out = nullptr;
    return s_confirmed;
}
