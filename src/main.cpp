// lumen main — 托盘/菜单/检查更新/主消息窗口/wWinMain
#include "lumen.h"

void AutoRampStop(){
    if (g_autoRamp) {
        g_autoRamp = false;
        g_rampDimming = false;   // 方向标记随 ramp 生命周期复位，避免泄漏到下一次定时调亮 ramp
        if (g_msg) KillTimer(g_msg, TMR_AUTO_RAMP);
    }
}

HICON MakeIcon(int size){
    Bitmap bmp(size, size, PixelFormat32bppARGB);
    Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.Clear(Color(0, 0, 0, 0));
    // 徽章风格（与 exe 图标参考图纸同源）：圆角方形 + 主题感知配色
    float s = (float)size, inset = s * 0.05f, w = s - inset * 2;
    GraphicsPath badge;
    RoundRect(badge, RectF(inset, inset, w, w), w * 0.28f);
    LinearGradientBrush bg(PointF(0, inset), PointF(0, inset + w),
        g_dark ? Color(255, 38, 51, 74) : Color(255, 252, 253, 255),
        g_dark ? Color(255, 19, 29, 44) : Color(255, 224, 231, 243));
    g.FillPath(&bg, &badge);
    Pen rim(g_dark ? Color(255, 58, 74, 102) : Color(255, 202, 212, 228), s * 0.03f);
    g.DrawPath(&rim, &badge);
    float c = size / 2.f;
    // 与主面板按钮同源：浅色纯太阳 / 深色月亮
    if (g_dark) DrawMoon(g, c, c, size * 0.26f, Color(255, 232, 192, 122));
    else        DrawCleanSun(g, c, c, size * 0.26f, Color(255, 122, 150, 186));

    HBITMAP hb = nullptr;
    bmp.GetHBITMAP(Color(0, 0, 0, 0), &hb);
    HBITMAP mask = CreateBitmap(size, size, 1, 1, nullptr);
    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmColor = hb;
    ii.hbmMask = mask;
    HICON ic = CreateIconIndirect(&ii);
    DeleteObject(hb);
    DeleteObject(mask);
    return ic;
}

static int s_trayTries = 0;   // 开机自启时 Explorer 可能还没建好托盘，重试若干次
static bool s_startupMonsEmpty = false;   // 首次枚举没有屏幕：延迟扫描拿到后需要补做亮度恢复
static int s_startupScanTries = 0;

void AddTray(){
    if (g_tray) { Shell_NotifyIconW(NIM_DELETE, &g_nid); g_tray = false; }
    int s = GetSystemMetrics(SM_CXSMICON);
    if (s <= 0) s = 16;
    if (g_icon) DestroyIcon((HICON)g_icon);
    g_icon = MakeIcon(s);

    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_msg;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAY;
    g_nid.hIcon = (HICON)g_icon;
    wcsncpy(g_nid.szTip, L"lumen", 127);
    g_nid.szTip[127] = 0;
    g_tray = Shell_NotifyIconW(NIM_ADD, &g_nid) != FALSE;
    g_nid.uVersion = NOTIFYICON_VERSION;
    if (g_tray) {
        s_trayTries = 0;
        Shell_NotifyIconW(NIM_SETVERSION, &g_nid);
    } else if (g_msg) {
        SetTimer(g_msg, TMR_TRAY_RETRY, 3000, nullptr);   // Explorer 未就绪：稍后重试
    }

    // 托盘滚轮走 Raw Input（EarTrumpet 同款）：Win11 不向溢出面板图标转发 WM_MOUSEWHEEL，
    // 但原始输入直达本进程，配合图标矩形命中即可，无需 explorer 参与。幂等注册。
    // 鼠标设备不在这里注册：INPUTSINK 一挂上，系统里每个鼠标事件（移动也算）都会唤醒本线程，
    // 而它只服务于托盘图标/贴片上的滚轮——改由 RawMouseZoneTick 按光标位置按需装卸。
    // 同时注册键盘：熄屏状态下按键也能收到，用于唤醒恢复。
    // Consumer Control（0x0C/0x01）：键盘亮度键 0x006F/0x0070，Win11 不写外接屏 DDC，
    // 由 lumen 接管（GitHub issue #2）；其余 consumer 键（音量等）忽略，RIDEV_INPUTSINK 不吞键。
    RAWINPUTDEVICE rid[2]{};
    rid[0].usUsagePage = 0x01;
    rid[0].usUsage = 0x06;              // keyboard
    rid[0].dwFlags = RIDEV_INPUTSINK;   // 无焦点也接收，不吞键，热键不受影响
    rid[0].hwndTarget = g_msg;
    rid[1].usUsagePage = 0x0C;
    rid[1].usUsage = 0x01;              // consumer control
    rid[1].dwFlags = RIDEV_INPUTSINK;
    rid[1].hwndTarget = g_msg;
    RegisterRawInputDevices(rid, 2, sizeof(RAWINPUTDEVICE));
}

static bool IsWin11OrLater(){
    static const bool win11 = []{
        typedef LONG(WINAPI* PFN_RGV)(OSVERSIONINFOW*);
        auto rgv = (PFN_RGV)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
        OSVERSIONINFOW vi{};
        vi.dwOSVersionInfoSize = sizeof(vi);
        return rgv && rgv(&vi) == 0 && vi.dwBuildNumber >= 22000;
    }();
    return win11;
}

// 图标是否被提升到任务栏上。Windows 给每个托盘图标记一条 HKCU\Control Panel\NotifyIconSettings\<hash>
// （按 ExecutablePath + UID 认），IsPromoted==1 表示直接摆在任务栏上；没写或为 0 表示收在折叠区。
// 只在 Windows 11 及以上有这套语义，结果缓存 2 秒——用户只会在设置里改它。
static ULONGLONG s_promotedAt = 0;
static bool s_promotedCache = false;

static bool TrayIconPromoted(){
    ULONGLONG now = GetTickCount64();
    if (s_promotedAt && now - s_promotedAt < 2000) return s_promotedCache;
    s_promotedAt = now ? now : 1;
    s_promotedCache = false;
    wchar_t exe[1024]{};
    DWORD n = GetModuleFileNameW(nullptr, exe, 1024);
    if (!n || n >= 1024) return false;
    HKEY k = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Control Panel\\NotifyIconSettings", 0, KEY_READ, &k) != ERROR_SUCCESS)
        return false;
    for (DWORD i = 0;; ++i) {
        wchar_t name[96]{};
        DWORD nlen = 96;
        if (RegEnumKeyExW(k, i, name, &nlen, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        HKEY sub = nullptr;
        if (RegOpenKeyExW(k, name, 0, KEY_QUERY_VALUE, &sub) != ERROR_SUCCESS) continue;
        wchar_t path[1024]{};
        DWORD uid = 0, prom = 0, cbPath = sizeof(path), cbUid = sizeof(uid), cbProm = sizeof(prom);
        bool same =
            RegGetValueW(sub, nullptr, L"ExecutablePath", RRF_RT_REG_SZ, nullptr, path, &cbPath) == ERROR_SUCCESS &&
            _wcsicmp(path, exe) == 0 &&
            RegGetValueW(sub, nullptr, L"UID", RRF_RT_REG_DWORD, nullptr, &uid, &cbUid) == ERROR_SUCCESS &&
            uid == g_nid.uID;
        bool promoted = same &&
            RegGetValueW(sub, nullptr, L"IsPromoted", RRF_RT_REG_DWORD, nullptr, &prom, &cbProm) == ERROR_SUCCESS &&
            prom == 1;
        RegCloseKey(sub);
        if (same) { s_promotedCache = promoted; break; }
    }
    RegCloseKey(k);
    return s_promotedCache;
}

// 折叠面板（点「^」弹出的那块）打开着时取它的矩形
static bool OverflowFlyoutRect(RECT* rc){
    HWND w = FindWindowW(L"TopLevelWindowForOverflowXamlIsland", nullptr);
    if (!w) w = FindWindowW(L"NotifyIconOverflowWindow", nullptr);
    return w && IsWindowVisible(w) && GetWindowRect(w, rc) ? true : false;
}
static bool OverflowFlyoutOpen(){
    RECT r{};
    return OverflowFlyoutRect(&r);
}

bool IconRect(RECT* rc){
    NOTIFYICONIDENTIFIER id{};
    id.cbSize = sizeof(id);
    id.hWnd = g_msg;
    id.uID = 1;
    if (Shell_NotifyIconGetRect(&id, rc) != S_OK) return false;
    if (rc->right <= rc->left || rc->bottom <= rc->top) return false;
    RECT virt{
        GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN),
        GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN),
        GetSystemMetrics(SM_YVIRTUALSCREEN) + GetSystemMetrics(SM_CYVIRTUALSCREEN) };
    RECT tmp;
    if (!IntersectRect(&tmp, rc, &virt)) return false;
    // 图标收在折叠区时，上面的接口不报错，而是把「^」按钮的矩形报成图标位置（实测所有被收起的图标
    // 报的都是同一个矩形），滚轮命中会把「停在 ^ 上」误当成「停在图标上」。折叠面板打开时图标是真的
    // 在面板里、够得着，所以只在「收起且面板没开」时判为不可达；Win10 没有这套语义，沿用旧判断。
    return !IsWin11OrLater() || TrayIconPromoted() || OverflowFlyoutOpen();
}

void RemoveTray(){
    if (g_tray) { Shell_NotifyIconW(NIM_DELETE, &g_nid); g_tray = false; }
}

// 显示器友好名只在需要时异步取：启动首扫后，以及每次显示变化把 g_namesDone 清掉之后。
// 以前只有「打开面板」会触发，于是启动后、切分辨率/睡眠唤醒后，贴片读数和 OSD 里的名字一直是
// 占位名（显示器 1/2）或旧映射，要等用户开一次面板才对得上。
void RefreshNamesIfNeeded(){
    if (g_namesDone || g_nm.busy.load()) return;   // busy：已有一轮在取，到了会刷新
    g_namesDone = true;
    RefreshNamesAsync();
}

void ShowPanel(){
    if (!g_hwnd) {
        g_mons = Scan();
        ApplyNames(g_mons);
        RefreshNamesIfNeeded();
        MatchSavedSelection();
        g_page = g_wantSettings ? 1 : 0;
        g_subScroll = 0;
        g_wantSettings = false;
        if (g_sel >= 0 && g_sel < (int)g_mons.size()) {
            if (Adjustable(g_mons[g_sel])) g_val = g_mons[g_sel].pct;
            // 否则保持上次 g_val：不要掉进下面去算别的屏平均值（会串屏）
        } else {
            int sum = 0, n = 0;
            for (auto& m : g_mons) if (Adjustable(m)) { sum += m.pct; ++n; }
            if (n) g_val = sum / n;   // 无任何可用值时保持上次 g_val，不再塞 50（issue #14）
        }
        g_dpi = 96;
        g_hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED, kPanelClass, L"lumen",
            WS_POPUP, 0, 0, (int)(Scale(PANEL_W) * UI_SCALE), (int)(Scale(PageH()) * UI_SCALE),
            nullptr, nullptr, g_inst, nullptr);
        if (!g_hwnd) return;
        g_panelBorn = GetTickCount();
    }
    // 打开面板即时校准：主动刷新 HDR 状态与 SDR 白电平锚点，消除后台轮询 3s 周期造成的瞬时跳变
    RefreshHdrFlags(g_mons);
    SyncSdrAnchors();
    PlacePanel();
    ShowWindow(g_hwnd, SW_SHOW);
    ForceForeground(g_hwnd);
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

void TogglePanel(){
    if (g_hwnd && IsWindowVisible(g_hwnd)) HidePanel();
    else ShowPanel();
}


// 自动模式与 HDR 状态同步：HDR 开启即接管软件调光（部分固件对 0x10 是「假成功」——
// 写入/读回都正常但画面不变，靠失败检测永远触发不了）；HDR 关闭则回退 DDC 背光。
static bool AutoGammaSync(){
    if (g_hdrAny.load() && g_gammaDim == 2 && !g_gammaEngaged) {
        g_gammaEngaged = true;
        g_gammaDead.store(false);
        CaptureSdrAnchors();                   // 以当前 SDR 白电平为 100% 锚点
        Post(g_val);
        static bool told = false;              // 气泡每个进程只提示一次，避免频繁切 HDR 时打扰
        if (!told && g_msg) { told = true; PostMessageW(g_msg, WM_AUTOGAMMA, 0, 0); }
        return true;
    }
    if (!g_hdrAny.load() && g_gammaEngaged) {
        g_gammaEngaged = false;
        RestoreSdrWhiteAll();                  // 还原接管前的 SDR 白电平
        ResetGammaAll();
        OverlayCloseAll();
        Post(g_val);                           // 回 DDC 背光通路
        return true;
    }
    return false;
}

void DoGammaToggle(){                        // 单键循环：关 → HDR 下自动 → 始终开启 → 关
    bool wasActive = GammaActive();
    g_gammaDim = (g_gammaDim == 0) ? 2 : (g_gammaDim == 2 ? 1 : 0);
    if (g_gammaDim != 2) g_gammaEngaged = false;   // 离开自动模式：解除运行时触发
    else if (g_hdrAny.load()) g_gammaEngaged = true;   // 切到自动时 HDR 已开着：立即接管
    RegPut(L"GammaDim", g_gammaDim);
    bool active = GammaActive();
    if (active) g_gammaDead.store(false);          // 重新启用：给 gamma LUT 一次重新判定的机会
    else { RestoreSdrWhiteAll(); ResetGammaAll(); OverlayCloseAll(); }   // 待命/关闭：还原 SDR 白电平、LUT 与遮罩
    if (active || wasActive) Post(g_val);          // 通路切换后按当前亮度重放
}

void ToggleHdr(){
    if (g_hdrSwitching) return;                       // 防连点：切换中锁定
    if (g_sel < 0 || g_sel >= (int)g_mons.size()) return;   // 「全部显示器」：外层已引导选择单屏
    const Mon& m = g_mons[g_sel];
    if (m.wmi || !m.hdrCapable) return;               // 内置屏 / 不支持 HDR：按钮已禁用
    std::wstring gdi = m.gdiDev.empty() ? m.dev : m.gdiDev;
    bool target = !m.hdr;
    g_hdrSwitching = true;
    if (!SetAdvancedColorState(gdi, target)) {
        g_hdrSwitching = false;                       // 切换失败立即解锁，避免卡死
    }
    // 切换会广播 WM_DISPLAYCHANGE → OnMsgDisplayChange 重扫 + AutoGammaSync + SetTimer(TMR_RESCAN)。
    // 这里也兜底设一次：即使广播丢失，3.5s 后仍会重扫校准并解锁。
    if (g_msg) {
        KillTimer(g_msg, TMR_RESCAN);
        SetTimer(g_msg, TMR_RESCAN, 3500, nullptr);
    }
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

void ShowMenu(){
    POINT pt;
    GetCursorPos(&pt);
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, 1, tr(S_SHOWPANEL));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, 5, tr(S_SETTINGS));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, ID_EXIT, tr(S_EXIT));
    SetForegroundWindow(g_msg);
    int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, g_msg, nullptr);
    DestroyMenu(m);

    if (cmd == 1) ShowPanel();
    else if (cmd == 5) {
        ShowPanel();
        g_page = 1;
        g_subScroll = 0;
        PlacePanel();
        if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
    }
    else if (cmd == ID_EXIT) PostMessageW(g_msg, WM_CLOSE, 0, 0);
}

bool HostIsPublic(const wchar_t* host){
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;   // GetAddrInfoW 需先初始化 Winsock
    ADDRINFOW* ai = nullptr;
    ADDRINFOW hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    if (GetAddrInfoW(host, L"443", &hints, &ai) != 0) { WSACleanup(); return false; }
    bool ok = ai != nullptr;
    for (ADDRINFOW* p = ai; p && ok; p = p->ai_next) {
        wchar_t ip[128] = L"";
        DWORD len = 128;
        if (WSAAddressToStringW(p->ai_addr, (DWORD)p->ai_addrlen, nullptr, ip, &len) != 0) continue;
        if (wcsncmp(ip, L"127.", 4) == 0 || wcsncmp(ip, L"10.", 3) == 0 ||
            wcsncmp(ip, L"192.168.", 8) == 0 || wcsncmp(ip, L"169.254.", 8) == 0 ||
            wcsncmp(ip, L"0.", 2) == 0)
            ok = false;
        if (ok && wcsncmp(ip, L"172.", 4) == 0) {
            int o2 = _wtoi(ip + 4);
            if (o2 >= 16 && o2 <= 31) ok = false;
        }
        if (ok && p->ai_family == AF_INET6) {
            if (wcsncmp(ip, L"::1", 3) == 0 || wcsncmp(ip, L"fc", 2) == 0 ||
                wcsncmp(ip, L"fd", 2) == 0 || wcsncmp(ip, L"fe80", 4) == 0)
                ok = false;
        }
    }
    FreeAddrInfoW(ai);
    WSACleanup();
    return ok;
}

bool TagNewer(const wchar_t* tag){
    int a1 = 0, a2 = 0, a3 = 0, b1 = 0, b2 = 0, b3 = 0;
    swscanf(APP_VERSION, L"%d.%d.%d", &a1, &a2, &a3);
    if (swscanf(tag, L"v%d.%d.%d", &b1, &b2, &b3) != 3 &&
        swscanf(tag, L"%d.%d.%d", &b1, &b2, &b3) != 3) return false;
    if (b1 != a1) return b1 > a1;
    if (b2 != a2) return b2 > a2;
    return b3 > a3;
}

struct UpdateCheckJob { ULONG_PTR seq; };

// 更新线程退出同步：进程退出时线程可能正阻塞在 WinHttp 收发（最长 5s 超时），
// 无人等它就会与 C++ 静态析构赛跑（0xC0000409 同族，见 g_nameTh 的先例）。
// 做法：保留线程句柄；在途的 HINTERNET 用轻量锁保护，退出时主动关闭句柄打断阻塞，再限时等待。
static HANDLE             g_updateTh    = nullptr;
static SRWLOCK            g_httpLock    = SRWLOCK_INIT;
static HINTERNET          g_httpHandles[3] = {};   // [0]=session [1]=connect [2]=request
std::atomic<bool>         g_exiting{false};

// 在锁内登记一个在途句柄（slot 见上）。退出中（g_exiting）拒绝登记：此时退出路径的
// HttpAbortAll 可能已经跑完，若线程在 WinHttpOpen 成功之后、HttpTrack 之前被抢，句柄会漏网，
// 线程将带着未登记句柄阻塞满 5s。返回 false 时调用方必须立即关掉自己的句柄并退出请求。
static bool HttpTrack(int slot, HINTERNET h){
    AcquireSRWLockExclusive(&g_httpLock);
    if (g_exiting.load(std::memory_order_relaxed)) { ReleaseSRWLockExclusive(&g_httpLock); return false; }
    g_httpHandles[slot] = h;
    ReleaseSRWLockExclusive(&g_httpLock);
    return true;
}
// 工作线程收尾：锁内取出自己要关的句柄并清空登记，避免与退出路径重复 CloseHandle
static HINTERNET HttpUntrack(int slot){
    AcquireSRWLockExclusive(&g_httpLock);
    HINTERNET h = g_httpHandles[slot];
    g_httpHandles[slot] = nullptr;
    ReleaseSRWLockExclusive(&g_httpLock);
    return h;
}
// 退出路径：锁内取走全部在途句柄并关闭，主动打断阻塞中的 Send/Receive（它们会以错误返回）
static void HttpAbortAll(){
    HINTERNET hs[3];
    AcquireSRWLockExclusive(&g_httpLock);
    for (int i = 0; i < 3; ++i) { hs[i] = g_httpHandles[i]; g_httpHandles[i] = nullptr; }
    ReleaseSRWLockExclusive(&g_httpLock);
    for (int i = 2; i >= 0; --i) if (hs[i]) WinHttpCloseHandle(hs[i]);
}

DWORD WINAPI CheckUpdateTh(LPVOID lp){
    std::unique_ptr<UpdateCheckJob> job((UpdateCheckJob*)lp);
    const ULONG_PTR seq = job->seq;
    LOGDBG(L"update", L"thread begin seq=%lu", (unsigned long)seq);

    // 所有提前 return 都由析构补发 Failed：手动检测不会永远停在「检查中」。
    // 结果只投递消息，不在工作线程碰 UI 状态（序号用于丢弃超时后迟到的旧结果）。
    // 退出中（g_exiting）不再投递：窗口可能已销毁，消息会打到无效句柄。
    struct Report {
        ULONG_PTR seq;
        bool posted = false;
        ~Report(){
            if (posted || g_exiting.load() || !IsWindow(g_msg)) return;
            PostMessageW(g_msg, WM_UPDATE_FAIL, 0, (LPARAM)seq);
        }
        void UpToDate(){
            posted = true;
            if (!g_exiting.load() && IsWindow(g_msg)) PostMessageW(g_msg, WM_UPDATE_OK, 0, (LPARAM)seq);
        }
        void Available(wchar_t* tag){
            posted = true;
            if (g_exiting.load() || !IsWindow(g_msg) || !PostMessageW(g_msg, WM_UPDATE, (WPARAM)tag, (LPARAM)seq)) free(tag);
        }
    } report{seq};

    URL_COMPONENTSW uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[64] = L"", path[256] = L"";
    uc.lpszHostName = host;  uc.dwHostNameLength = 63;
    uc.lpszUrlPath = path;   uc.dwUrlPathLength = 255;
    if (!WinHttpCrackUrl(kUrlApiLatest, 0, 0, &uc))
        return 0;
    if (wcscmp(host, L"api.github.com") != 0 || !HostIsPublic(host)) return 0;

    RegPut(L"LastUpdateCheck", (int)time(nullptr));          // 失败也记时，避免反复重试

    HINTERNET ses = WinHttpOpen(L"Lumen-Updater", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) return 0;
    if (!HttpTrack(0, ses)) { WinHttpCloseHandle(ses); return 0; }   // 退出竞态：拒登即收手
    WinHttpSetTimeouts(ses, 5000, 5000, 5000, 5000);
    HINTERNET con = WinHttpConnect(ses, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (con && !HttpTrack(1, con)) { WinHttpCloseHandle(con); WinHttpCloseHandle(ses); return 0; }
    HINTERNET req = con ? WinHttpOpenRequest(con, L"GET", path, nullptr, WINHTTP_NO_REFERER,
                                             WINHTTP_DEFAULT_ACCEPT_TYPES,
                                             WINHTTP_FLAG_SECURE) : nullptr;
    if (req && !HttpTrack(2, req)) { WinHttpCloseHandle(req); WinHttpCloseHandle(con); WinHttpCloseHandle(ses); return 0; }
    std::string body;
    bool httpOk = false;
    if (req && WinHttpSendRequest(req, L"Accept: application/vnd.github+json\r\n", -1,
                                  WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(req, nullptr)) {
        DWORD status = 0, sz = sizeof(status);
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
        if (status == 200) {
            httpOk = true;
            for (;;) {
                DWORD rd = 0;
                char buf[4096];
                if (!WinHttpReadData(req, buf, sizeof(buf), &rd) || rd == 0) break;
                body.append(buf, rd);
                if (body.size() > 1 << 20) break;
            }
        }
    }
    // 退出路径可能已抢先把句柄关掉并清空登记：此处只关仍登记着的，避免重复 CloseHandle
    HINTERNET h2 = HttpUntrack(2), h1 = HttpUntrack(1), h0 = HttpUntrack(0);
    if (h2) WinHttpCloseHandle(h2);
    if (h1) WinHttpCloseHandle(h1);
    if (h0) WinHttpCloseHandle(h0);

    LOGDBG(L"update", L"http done seq=%lu ok=%d bytes=%zu", (unsigned long)seq, (int)httpOk, body.size());
    if (!httpOk) return 0;

    size_t p = body.find("\"tag_name\":\"v");
    if (p == std::string::npos) p = body.find("\"tag_name\":\"");
    if (p == std::string::npos) return 0;
    p += strlen("\"tag_name\":\"");
    size_t e = body.find('"', p);
    if (e == std::string::npos || e - p > 31) return 0;
    std::string tag = body.substr(p, e - p);
    int wlen = MultiByteToWideChar(CP_UTF8, 0, tag.c_str(), -1, nullptr, 0);
    if (wlen <= 0 || wlen > 32) return 0;
    wchar_t* wtag = (wchar_t*)malloc(wlen * sizeof(wchar_t));
    if (!wtag) return 0;
    MultiByteToWideChar(CP_UTF8, 0, tag.c_str(), -1, wtag, wlen);
    if (!TagNewer(wtag)) { free(wtag); report.UpToDate(); return 0; }
    report.Available(wtag);
    return 0;
}

// —— 检查更新：结果态直接落地 ——
// 视觉状态只在主线程改；工作线程只负责投递 WM_UPDATE / WM_UPDATE_OK / WM_UPDATE_FAIL。
// 结果态（已是最新 / 发现新版 / 失败）持久保留，直到下一次检查覆盖，不再自动回落。
static void StopUpdateTimers(){
    KillTimer(g_msg, TMR_UPDATE_ANIM);
    KillTimer(g_msg, TMR_UPDATE_WATCH);
}

static void FinishUpdateCheck(UpdateBtnState result){
    g_updateChecking.store(false);
    g_updateCheckManual = false;
    g_updateLastCheckAt = (int)time(nullptr);     // 无论结果如何都记时间：状态行显示「上次检查 HH:MM」
    StopUpdateTimers();
    if (result == UpdateBtnState::UpToDate) g_remoteVer.clear();   // 远端已撤回发布 / 本地已是最新
    g_updateBtnState = result;
    if (g_hwnd) { TouchPageCache(); InvalidateRect(g_hwnd, nullptr, FALSE); }
}

static void BeginUpdateThread(bool manual){
    if (g_updateChecking.exchange(true)) return;
    if (manual) {
        KillTimer(g_msg, TMR_UPDATE_AUTO);
        g_updateCheckManual = true;
        g_updateBtnState = UpdateBtnState::Checking;
        SetTimer(g_msg, TMR_UPDATE_ANIM, 16, nullptr);     // spinner 旋转：16ms 置脏重建内容缓存
        SetTimer(g_msg, TMR_UPDATE_WATCH, UPDATE_WATCHDOG_MS, nullptr);
        if (g_hwnd) { TouchPageCache(); InvalidateRect(g_hwnd, nullptr, FALSE); }
    } else {
        g_updateCheckManual = false;
    }

    ULONG_PTR seq = ++g_updateCheckSeq;
    auto* job = new UpdateCheckJob{seq};
    HANDLE th = CreateThread(nullptr, 0, CheckUpdateTh, job, 0, nullptr);
    if (th) {
        g_updateTh = th;                      // 保留句柄：退出时限时等待/打断，不再丢弃
    } else {
        delete job;
        g_updateChecking.store(false);
        if (manual) FinishUpdateCheck(UpdateBtnState::Failed);
    }
}

void TriggerUpdateCheck(bool force){
    if (force) {
        // 已知有更新：按钮此时是「前往更新」，点击直接跳转
        if (g_updateBtnState == UpdateBtnState::UpdateAvailable && !g_remoteVer.empty()) {
            OpenUpdatePage();
            return;
        }
        if (g_updateChecking.load()) {
            // 启动静默检测在途：升级为可见检测，已可见则防抖忽略
            if (g_updateCheckManual) return;
            g_updateCheckManual = true;
            g_updateBtnState = UpdateBtnState::Checking;
            KillTimer(g_msg, TMR_UPDATE_AUTO);
            SetTimer(g_msg, TMR_UPDATE_ANIM, 16, nullptr);
            SetTimer(g_msg, TMR_UPDATE_WATCH, UPDATE_WATCHDOG_MS, nullptr);
            if (g_hwnd) { TouchPageCache(); InvalidateRect(g_hwnd, nullptr, FALSE); }
            return;
        }
        BeginUpdateThread(true);
        return;
    }

    // 启动静默检测：先按 24h 冷却决定是否安排；8 秒延迟只挂一次性 timer，
    // 不提前占用 g_updateChecking（否则用户在延迟窗口内点击会被误判为"检查中"而没反馈）。
    if (g_updateChecking.load()) return;
    time_t now = time(nullptr);
    int last = RegGet(L"LastUpdateCheck", 0);
    if (last > 0 && (int)now - last < 86400) return;
    SetTimer(g_msg, TMR_UPDATE_AUTO, 8000, nullptr);
}

void OpenUpdatePage(){
    std::wstring url = kUrlReleases;
    if (!g_remoteVer.empty())
        url = L"https://github.com/iosvcnm/lumen/releases/tag/v" + g_remoteVer;
    ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNOACTIVATE);
}

LRESULT CALLBACK MouseLL(int code, WPARAM wp, LPARAM lp){
    // 任务栏贴片：点击全部由钩子接管并吞掉。任务栏在前台时会盖住贴片的命中层，
    // 钩子仍能拿到点击；双击打开面板，也避免任务栏抢前台/误触底下的任务按钮。
    if (code == HC_ACTION && g_msg && (wp == WM_LBUTTONDOWN || wp == WM_LBUTTONUP)) {
        auto* ms = (MOUSEHOOKSTRUCTEX*)lp;
        bool inBadge = g_badgeShown && PtInRect(&g_badgeRect, ms->pt);
        if (inBadge) {
            if (wp == WM_LBUTTONDOWN) {
                DWORD now = GetTickCount();
                int tol = 8;
                if (g_badgeLastClick &&
                    now - g_badgeLastClick <= (DWORD)GetDoubleClickTime() &&
                    abs(ms->pt.x - g_badgeLastClickPt.x) <= tol &&
                    abs(ms->pt.y - g_badgeLastClickPt.y) <= tol) {
                    g_badgeLastClick = 0;
                    g_badgeHoverSince = 0;
                    PostMessageW(g_msg, WM_BADGEOPEN, 0, 0);
                } else {
                    g_badgeLastClick = now;
                    g_badgeLastClickPt = ms->pt;
                }
            }
            return 1;
        }
        if (wp == WM_LBUTTONDOWN) g_badgeLastClick = 0;   // 在贴片外按下：打断双击序列
    }
    // 滚轮不经过本钩子：统一由主窗口的 WM_INPUT（Raw Input）处理，
    // 避免同一次滚轮在两条通路上各调一次亮度。
    return CallNextHookEx(g_mouseLL, code, wp, lp);
}

void CALLBACK WinEventProc(HWINEVENTHOOK, DWORD ev, HWND hwnd, LONG, LONG, DWORD, DWORD){
    if (ev != EVENT_SYSTEM_FOREGROUND) return;
    if (hwnd) {
        if (hwnd == g_hwnd || hwnd == g_osd) return;
        wchar_t cls[96]{};
        GetClassNameW(hwnd, cls, 96);
        if (!wcscmp(cls, kPanelClass) || !wcscmp(cls, kOsdClass)) return;
        if (!wcscmp(cls, L"#32768")) return;                                  // 系统菜单
        if (!wcscmp(cls, L"LumenCtxMenu") || !wcscmp(cls, L"LumenRename")) return;   // 自绘右键菜单 / 内联编辑框
        if (!wcscmp(cls, L"Shell_TrayWnd") || !wcscmp(cls, L"TrayNotifyWnd") ||
            !wcscmp(cls, L"NotifyIconOverflowWindow") ||
            !wcscmp(cls, L"TopLevelWindowForOverflowXamlIsland")) return;    // 任务栏/托盘
    }
    DWORD now = GetTickCount();
    if (!g_hwnd || !IsWindowVisible(g_hwnd)) return;
    if (g_dragging || g_renaming) return;   // 拖动中 / 重命名流程中不隐藏（含右键菜单与内联编辑框）
    // 注：下拉菜单展开时不再拦截——点到「软件面板以外」的其它程序/桌面时，面板应一并关闭
    // 刚打开面板的前台切换抖动：不能直接丢弃，否则「快速点其它地方」后不会隐藏；冷却期内到点复查
    DWORD age = now - g_panelBorn;
    if (age < 600) { SetTimer(g_hwnd, TMR_AUTOHIDE, 600 - age, nullptr); return; }
    HidePanel();
}

void RampPost(int pct){
    g_rampPost = true;
    Post(pct);
    g_rampPost = false;
}

void AutoRampTick(){
    if (!g_autoRamp || g_screenOff) { AutoRampStop(); return; }   // 关闭开关不打断过渡，滑完为止；熄屏仍终止
    ++g_autoTick;
    if (g_autoTick >= g_rampTicks) {
        bool dimming = g_rampDimming;        // 先取方向（AutoRampStop 会复位它）
        AutoRampStop();                      // 清 g_autoRamp/g_rampDimming
        if (dimming) {                       // 自动降暗收尾：Last_ 只存非降暗基准，压暗值不落盘（issue #15）
            g_rampPost = true;               // 同线程同步段内覆盖，写入后立即复位，严禁跨分支泄漏
            Post(g_autoTo);
            g_rampPost = false;
        } else {
            Post(g_autoTo);                  // 定时调亮 / 恢复收尾：目标即基准，正常落盘
        }
        return;
    }
    int v = (int)lround(g_autoFrom + (g_autoTo - g_autoFrom) * (double)g_autoTick / g_rampTicks);
    if (v != g_val) RampPost(v);
}

void StartAutoRamp(int from, int to, int ticks){
    g_autoFrom = from;
    g_autoTo   = to;
    g_autoTick = 0;
    g_rampTicks = (ticks > 0) ? ticks : AUTO_RAMP_TICKS;
    g_autoRamp = true;
    SetTimer(g_msg, TMR_AUTO_RAMP, AUTO_RAMP_TIMER_MS, nullptr);
}

void ApplyAutoBrightness(){
    if (!g_cfgAuto || g_screenOff) { g_autoEngaged = false; return; }   // 熄屏期间不写亮度，避免覆盖恢复快照与 Last_ 记忆
    SYSTEMTIME st{};
    GetLocalTime(&st);
    double h = st.wHour + st.wMinute / 60.0;
    double s0 = g_cfgStartH, s1 = g_cfgEndH;
    if (s1 <= s0) s1 = s0 + 1;
    const double ramp = 8.0 / 60.0;          // 到点后 8 分钟渐变（用户要求的 5~10 分钟区间）
    double day = g_dayPct, night = g_nightPct;
    double pct;
    if (h < s0)             pct = night;                                      // 天亮前
    else if (h < s0 + ramp) pct = night + (day - night) * (h - s0) / ramp;    // 到开始时间：升到日间亮度
    else if (h < s1)        pct = day;                                        // 白天保持
    else if (h < s1 + ramp) pct = day + (night - day) * (h - s1) / ramp;      // 到结束时间：降到夜间亮度
    else                    pct = night;                                      // 夜间保持
    int target = (int)lround(pct);
    if (g_idleDimmed) {                       // 静止降暗中：只更新基准并重写压暗值，硬件保持暗态不闪跳
        g_dimBase = target;
        g_dimTarget = dimPctOf(g_dimBase);
        g_rampPost = true;                    // 压暗值不落 Last_（同降暗收尾语义）；同步段内复位
        Post(g_dimTarget);
        g_rampPost = false;
        return;
    }
    if (!g_autoEngaged) {                     // 刚打开（0→1）：从当前亮度 5 秒滑到目标，不跳变
        g_autoEngaged = true;
        if (g_autoRamp) return;
        int cur = g_val;
        if (target != cur && abs(target - cur) >= 2) {
            g_rampDimming = false;                // 定时调亮方向：收尾落盘目标值
            StartAutoRamp(cur, target, AUTO_RAMP_TICKS); return;
        }
    } else if (g_autoRamp) {
        return;                               // 过渡进行中：60s 定时器不插手，每 tick 收敛到目标
    }
    Post(target);
}

LRESULT OnMsgRawInput(HWND /*hwnd*/, LPARAM lp){
    BYTE buf[256];
    UINT sz = sizeof(buf);
    if (GetRawInputData((HRAWINPUT)lp, RID_INPUT, buf, &sz, sizeof(RAWINPUTHEADER)) != (UINT)-1) {
        const RAWINPUT* ri = (const RAWINPUT*)buf;
        if (ri->header.dwType == RIM_TYPEMOUSE && (ri->data.mouse.usButtonFlags & RI_MOUSE_WHEEL)) {
            short d = (short)ri->data.mouse.usButtonData;
            if (d) {
                POINT pt;
                GetCursorPos(&pt);
                if (BadgeHitTest(pt)) {
                    // 贴片悬停滚轮：读数就在眼前，不再弹 OSD；按实际格数即时生效
                    int steps = (d / WHEEL_DELTA) * g_step;
                    if (!steps) steps = d > 0 ? 1 : -1;   // 高精度滚轮（delta < 120）
                    Adjust(steps);                       // 按当前选中屏的实时值加减
                    BadgeInfoShow();                     // 滚动时把「名称 + 新数值」亮出来
                } else if (g_wheelTray) {
                    RECT rc{};
                    bool hit = IconRect(&rc) &&
                               pt.x >= rc.left && pt.x < rc.right && pt.y >= rc.top && pt.y < rc.bottom;
                    if (hit) {
                        // 按实际格数即时生效：快速滚动时数值跟手，写入频率由 Writer 合并
                        int steps = (d / WHEEL_DELTA) * g_step;
                        if (!steps) steps = d > 0 ? 1 : -1;   // 高精度滚轮（delta < 120）
                        Post(g_val + steps);
                        ShowOsd();
                    }
                }
            }
        } else if (ri->header.dwType == RIM_TYPEHID && g_keyBright) {
            // 键盘亮度键（Consumer 0x006F 亮度+ / 0x0070 亮度−）：报告 = report ID + 16 位小端用法码，
            // 不同键盘 report ID/布局不同，按 16 位窗口扫描匹配，不依赖固定偏移
            unsigned long long now = GetTickCount64();
            if (now - g_lastKeyTick >= 160) {          // 去抖：按住键 auto-repeat ~30/s，否则 OSD/写入被刷爆
                const BYTE* rep = ri->data.hid.bRawData;
                UINT len = ri->data.hid.dwSizeHid * ri->data.hid.dwCount;
                if (len > 64) len = 64;                // consumer 报告极小；缓冲 256 字节，bRawData 偏移 <32，安全
                for (UINT i = 0; i + 1 < len; ++i) {
                    UINT16 u = (UINT16)rep[i] | ((UINT16)rep[i + 1] << 8);
                    if (u == 0x006F || u == 0x0070) {
                        g_lastKeyTick = now;
                        Adjust(u == 0x006F ? g_step : -g_step);
                        ShowOsd();
                        break;
                    }
                }
            }
        }
    }
    return 0;
}

// 鼠标 Raw Input 按需注册。INPUTSINK 注册期间系统里每个鼠标事件都会唤醒本线程（移动也算，实测约 17µs/次），
// 而它只服务于「托盘图标 / 贴片上滚轮」。所以只在光标位于任务栏及其上方一小段时才注册，其余时间卸掉，
// 由 TMR_RAWZONE 每 100ms 看一次光标。进区后最多 100ms 才生效，刚进区就滚的头一两下可能丢；
// 判定范围取整条任务栏（远大于图标），正常把鼠标移过去再滚感觉不到。自动隐藏的任务栏收起时
// 窗口只剩屏幕底边 2px，上方那段余量让「去底边唤出任务栏」的途中就已注册。
static bool s_rawMouseOn = false;

void RawMouseZoneTick(){
    bool want = false;
    if (g_wheelTray || g_cfgBadge) {
        HWND shell = FindWindowW(L"Shell_TrayWnd", nullptr);
        POINT pt{};
        RECT tr{};
        if (shell && GetCursorPos(&pt) && GetWindowRect(shell, &tr)) {
            typedef UINT(WINAPI* PFN)(HWND);
            static PFN dpiOf = (PFN)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
            UINT dpi = dpiOf ? dpiOf(shell) : 96;
            if (dpi < 96) dpi = 96;
            tr.top -= (int)dpi;                     // 任务栏上方 96 逻辑像素的余量
            want = PtInRect(&tr, pt) != FALSE;
        }
        // 折叠面板整体悬在任务栏上方，可能高过这段余量（实测图标比任务栏顶边高 123px）：面板开着时
        // 光标在面板里也要监听，否则图标收在折叠区的用户点开面板后，滚轮没反应。
        RECT fr{};
        if (!want && GetCursorPos(&pt) && OverflowFlyoutRect(&fr)) want = PtInRect(&fr, pt) != FALSE;
    }
    if (want == s_rawMouseOn) return;
    RAWINPUTDEVICE rid{};
    rid.usUsagePage = 0x01;              // generic desktop
    rid.usUsage = 0x02;                  // mouse
    if (want) {
        rid.dwFlags = RIDEV_INPUTSINK;   // 无焦点也接收
        rid.hwndTarget = g_msg;
    } else {
        rid.dwFlags = RIDEV_REMOVE;      // 此时 hwndTarget 必须为空
    }
    if (RegisterRawInputDevices(&rid, 1, sizeof(rid))) s_rawMouseOn = want;   // 失败则下一拍重试
}

void OnMsgTimer(HWND /*hwnd*/, WPARAM wp){
    if (wp == TMR_SCREENOFF) {               // 熄屏后等任意输入再点亮
        if (!g_screenOff) { KillTimer(g_msg, TMR_SCREENOFF); return; }
        LASTINPUTINFO li{};
        li.cbSize = sizeof(li);
        if (!GetLastInputInfo(&li)) return;
        if (GetTickCount() - g_offAt < 3000) {
            g_offInputBase = li.dwTime;      // 3 秒内的误触一律吞掉，不算唤醒输入
            return;
        }
        if (li.dwTime != g_offInputBase) {
            KillTimer(g_msg, TMR_SCREENOFF);
            RestoreFromScreenOff();
        }
        return;
    }
    if (wp == TMR_SAVER) {                   // 屏保轮询：输入时间戳变化即判定屏保退出
        if (!g_saverTick) { KillTimer(g_msg, TMR_SAVER); return; }
        LASTINPUTINFO li{};
        li.cbSize = sizeof(li);
        if (GetLastInputInfo(&li) && li.dwTime != g_saverInputBase &&
            GetTickCount() - g_saverTick >= 1000) {
            KillTimer(g_msg, TMR_SAVER);
            g_saverTick = 0;
            SetTimer(g_msg, TMR_WAKE_REPLAY, 700, nullptr);   // 等显示稳定后强制重放
        }
        return;
    }
    if (wp == TMR_WAKE_REPLAY) {             // 屏保退出/唤醒后：恢复记忆亮度
        KillTimer(g_msg, TMR_WAKE_REPLAY);
        // 重放前的竞态防护：等待窗口内又进入了降暗（或熄屏中）→ 全量重放会覆盖压暗值/污染
        // 熄屏快照，此时放弃本次重放（降暗/熄屏自己有完整的恢复路径）
        if (g_idleDimmed || g_screenOff) return;
        g_dispChangeTick = 0;                // 取消 gamma 写入静默期
        WriterClearSick();         // 清除 DDC 写入冷却期
        g_gammaDead.store(false);            // 唤醒后显示链路重建，复位 LUT 失效锁存
        DropDcCache();                       // 休眠后 DC 可能失效，重建
        g_mons = Scan();
        ApplyNames(g_mons);
        MatchSavedSelection();
        RestoreBrightness(true);             // 强制重放：不能依赖差值判断
        OverlayPrune();
        if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
        return;
    }
    if (wp == TMR_RESCAN) {                // 显示变化 3.5s 后：静默重扫，修正切换窗口内的可控性判定
        KillTimer(g_msg, TMR_RESCAN);
        g_mons = Scan();
        ApplyNames(g_mons);
        MatchSavedSelection();
        SyncValToSelection();        // 列表可能变了，g_val 跟着选择重算
        RefreshNamesIfNeeded();    // 上一轮没取到名字的话在这里补
        OverlayPrune();
        if (g_hdrSwitching) {              // HDR 按钮切换完成：重建基准锚点并解除防连点锁定
            g_hdrSwitching = false;
            CaptureSdrAnchors();
        }
        if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
        return;
    }
    if (wp == TMR_AUTO) ApplyAutoBrightness();
    if (wp == TMR_AUTO_RAMP) AutoRampTick();
    if (wp == TMR_SCROLL_ANIM) ScrollAnimTick();
    if (wp == TMR_FAST) {
        BadgeMaintain();                        // 任务栏贴片：位置/显隐/DPI/主题/设备名同步
    }
    if (wp == TMR_IDLE) {
        IdleDimTick();                          // 静止自动降暗巡检（1s 一跳）
    }
    if (wp == TMR_RAWZONE) RawMouseZoneTick();  // 光标进出任务栏区域 → 鼠标 Raw Input 按需装卸
    if (wp == TMR_HDR_POLL) {
        bool changed = RefreshHdrFlags(g_mons);
        if (AutoGammaSync()) changed = true;   // HDR 开 → 接管软件调光；HDR 关 → 回退 DDC
        if (SyncSdrAnchors()) changed = true;  // 用户拖了 Windows SDR 滑条 → 采纳为新锚点，百分比回 100
        if (changed) {
            // 刚退出降暗（2s ramp 结束后 4s 内）遇上 HDR 状态刷新：锚点/通路重建可能吞掉
            // 恢复写入且无重试（issue #15），挂 TMR_WAKE_REPLAY 延迟重放一次。
            // 延迟 2500ms 必须 > 恢复 ramp 总时长（10 tick × 200ms = 2000ms）：ramp 每一步
            // 都会把中间值写进 Last_，重放太早会和 ramp 抢写入、甚至回放出偏暗的中间值。
            // RestoreBrightness 按注册表 Last_ 恢复——用户期间手动调节已落 Last_，天然不被覆盖。
            if (!g_idleDimmed && g_idleExitTick &&
                GetTickCount() - g_idleExitTick < 6000) {
                SetTimer(g_msg, TMR_WAKE_REPLAY, 2500, nullptr);
            }
            if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);   // HDR 开/关 → 徽章自动出现/消失
        }
    }
    if (wp == TMR_UPDATE_ANIM) {                   // 检查中 spinner：16ms 置脏内容缓存重建；结束自动停表
        if (!g_updateChecking.load() || g_updateBtnState != UpdateBtnState::Checking) {
            KillTimer(g_msg, TMR_UPDATE_ANIM);
            return;
        }
        if (g_hwnd) { TouchPageCache(); InvalidateRect(g_hwnd, nullptr, FALSE); }
        return;
    }
    if (wp == TMR_UPDATE_AUTO) {                   // 启动 8s 后静默检测（此时才占用 g_updateChecking）
        KillTimer(g_msg, TMR_UPDATE_AUTO);
        if (!g_updateChecking.load()) BeginUpdateThread(false);
        return;
    }
    if (wp == TMR_UPDATE_WATCH) {                  // 手动检测超时兜底：网络层卡死也不再无限旋转
        KillTimer(g_msg, TMR_UPDATE_WATCH);
        if (g_updateChecking.load()) FinishUpdateCheck(UpdateBtnState::Failed);
        return;
    }
    if (wp == TMR_STARTUP_SCAN) {                  // 开机自启：等驱动/桌面稳定后补一次枚举
        KillTimer(g_msg, TMR_STARTUP_SCAN);
        bool wasEmpty = s_startupMonsEmpty;
        std::vector<Mon> fresh = Scan();
        if (!fresh.empty()) {
            g_mons = std::move(fresh);
            ApplyNames(g_mons);
            MatchSavedSelection();
            SyncValToSelection();
            RefreshNamesIfNeeded();    // 开机自启：首扫时 WMI 常常还没就绪，这里再试
            OverlayPrune();
            if (wasEmpty) {                        // 首次扫描为空：现在才拿到屏幕，补做恢复
                RestoreBrightness(true);
                ApplyAutoBrightness();
                BadgeApplyEnabled();
            }
            if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
            s_startupMonsEmpty = false;
            s_startupScanTries = 0;
        } else if (wasEmpty && ++s_startupScanTries < 3) {
            SetTimer(g_msg, TMR_STARTUP_SCAN, 3000, nullptr);   // 驱动仍未就绪：再等一轮
        } else {
            s_startupScanTries = 0;
        }
        return;
    }
    if (wp == TMR_TRAY_RETRY) {                    // Explorer 晚于自启就绪时补注册托盘图标
        KillTimer(g_msg, TMR_TRAY_RETRY);
        if (g_tray) { s_trayTries = 0; return; }
        if (++s_trayTries <= 10) AddTray();
        else s_trayTries = 0;
        return;
    }
}

void OnMsgUpdate(WPARAM wp, LPARAM lp){
    wchar_t* tag = (wchar_t*)wp;
    // 超时后迟到的旧结果一律丢弃（序号 + 检查中双保险）
    if ((ULONG_PTR)lp != g_updateCheckSeq || !g_updateChecking.load()) {
        free(tag);
        return;
    }
    bool manual = g_updateCheckManual;
    if (tag) {
        std::wstring ver(tag);
        if (!ver.empty() && (ver[0] == L'v' || ver[0] == L'V')) ver.erase(0, 1);
        g_remoteVer = ver;
        if (!manual) {                                // 启动静默检测：只在发现新版本时打扰
            std::wstring notified = RegGetStr(L"NotifiedVersion", L"");
            if (g_tray && notified != ver) {          // 同一版本只提醒一次
                wchar_t info[256];
                swprintf(info, 256, tr(S_UPDATENOTICE), ver.c_str());
                g_nid.uFlags |= NIF_INFO;
                wcsncpy(g_nid.szInfo, info, 255); g_nid.szInfo[255] = 0;
                wcsncpy(g_nid.szInfoTitle, L"lumen", 63); g_nid.szInfoTitle[63] = 0;
                g_nid.dwInfoFlags = NIIF_INFO;
                Shell_NotifyIconW(NIM_MODIFY, &g_nid);
                g_nid.uFlags &= ~NIF_INFO;
                RegPutStr(L"NotifiedVersion", ver);
            }
        }
    }
    free(tag);
    FinishUpdateCheck(UpdateBtnState::UpdateAvailable);
}

void OnMsgUpdateResult(LPARAM lp, bool ok){
    if ((ULONG_PTR)lp != g_updateCheckSeq) return;                    // 旧线程迟到的结果
    if (!g_updateChecking.load()) return;
    FinishUpdateCheck(ok ? UpdateBtnState::UpToDate : UpdateBtnState::Failed);
}

void OnMsgDisplayChange(HWND /*hwnd*/, UINT msg, WPARAM wp){
    if (msg == WM_POWERBROADCAST &&
        (wp == PBT_APMSUSPEND || wp == PBT_APMRESUMESUSPEND || wp == PBT_APMRESUMEAUTOMATIC)) {
        IdleDimReset();                // 睡眠/唤醒：清降暗态，唤醒后重新计时
        // 休眠唤醒：显示器常把亮度寄存器复位，延迟强制重放一次
        KillTimer(g_msg, TMR_WAKE_REPLAY);
        SetTimer(g_msg, TMR_WAKE_REPLAY, 700, nullptr);
    }
    g_dispChangeTick = GetTickCount();   // 模式切换窗口：暂停 gamma 写入避开 GDI 挂死
    g_gammaDead.store(false);            // 模式切换：重新判定 gamma LUT 是否可用
    g_namesDone = false;
    // 显示模式切换（含切 HDR）意味着用户正在主动操作系统显示设置：终止在途降暗/恢复 ramp，
    // 退出降暗态——否则 RestoreBrightness 拉到基准后，未停的 ramp 下个 200ms tick 又拽回
    // 中间值（回弹），或降暗 ramp 继续压暗到底（软硬态脱节）。与睡醒分支的 reset→replay 顺序一致。
    IdleDimReset();
    g_mons = Scan();
    ApplyNames(g_mons);
    MatchSavedSelection();
    RefreshNamesIfNeeded();       // 显示配置变了，dev 名可能已换主：立刻重取，别等用户开面板
    AutoGammaSync();           // HDR 开/关与自动模式同步（HDR 切换常走这条路径）
    RestoreBrightness(true);   // 强制重放：Scan 在切换窗口内用记忆值，不能靠差值判断跳过
    SetTimer(g_msg, TMR_RESCAN, 3500, nullptr);   // 窗口结束后用真实 DDC 状态修正可控性判定
    OverlayPrune();
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

void OnMsgClose(){
    // 更新线程退出同步第一步：置退出标志并主动关闭在途 HINTERNET，打断阻塞中的收发。
    // 实际等待放在 wWinMain 末尾（所有屏幕状态还原之后）——万一要 ExitProcess 兜底，
    // 那时亮度/白电平/gamma 已经恢复，不会把屏幕留在暗态。
    g_exiting.store(true);
    HttpAbortAll();
    LOGDBG(L"exit", L"OnMsgClose: exiting flag set, http aborted");
    if (g_screenOff) {                       // 退出时若仍处于熄屏：先点亮再退，避免屏幕留在黑屏状态
        g_screenOff = false;
        KillTimer(g_msg, TMR_SCREENOFF);
        for (auto& dev : g_offDevs) SetMonitorPowerDDC(dev, 1);
        if (g_offAll)
            PostMessageW(HWND_BROADCAST, WM_SYSCOMMAND, SC_MONITORPOWER, (LPARAM)-1);
        g_offDevs.clear();
        g_offSaved.clear();
    }
    if (g_kbHook) { UnhookWindowsHookEx(g_kbHook); g_kbHook = nullptr; }
    KillTimer(g_msg, TMR_FAST);
    RestoreSdrWhiteAll();                  // 退出前还原 SDR 白电平（若接管过）
    BadgeDestroy();
    RemoveTray();
    PostQuitMessage(0);
}

LRESULT CALLBACK MsgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp){
    switch (msg) {
    case WM_TRAY: {
        UINT tmsg = (UINT)LOWORD(lp);
        if (tmsg == WM_LBUTTONUP) TogglePanel();
        else if (tmsg == WM_RBUTTONUP) ShowMenu();
        return 0;
    }

    case WM_INPUT:                      // 托盘图标上滚轮：Raw Input 直达，不依赖 explorer 转发
        return OnMsgRawInput(hwnd, lp);

    case WM_HOTKEY:
        if (wp == HK_UP) { Adjust(g_step); ShowOsd(); }
        else if (wp == HK_DOWN) { Adjust(-g_step); ShowOsd(); }
        else if (wp == HK_TOGGLE) TogglePanel();
        return 0;

    case WM_BADGEOPEN:                    // 双击任务栏贴片
        BadgeInfoHide();
        g_badgeHoverSince = 0;
        ShowPanel();
        return 0;

    case WM_SHOW:
        ShowPanel();
        return 0;

    case WM_NAMES:
        if (wp) g_namesDone = false;      // 没取到（WMI 未就绪等）：留给下一次重扫描/开面板重试
        ApplyNames(g_mons);
        BadgeInvalidate();                // 贴片读数里的名字立即跟上，不等 500ms 慢循环
        if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
        return 0;

    case WM_DIM: {
        wchar_t* dev = (wchar_t*)wp;
        if (dev) {
            OverlayApply(dev, (int)lp);
            free(dev);
        }
        return 0;
    }

    case WM_AUTOGAMMA: {   // HDR 下 DDC 被固件锁定，Writer 已自动切到软件调光
        g_nid.uFlags |= NIF_INFO;
        wcsncpy(g_nid.szInfo, tr(S_AUTOGAMMA), 255); g_nid.szInfo[255] = 0;
        wcsncpy(g_nid.szInfoTitle, L"lumen", 63); g_nid.szInfoTitle[63] = 0;
        g_nid.dwInfoFlags = NIIF_INFO;
        Shell_NotifyIconW(NIM_MODIFY, &g_nid);
        g_nid.uFlags &= ~NIF_INFO;
        if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);   // 设置页开关状态同步
        return 0;
    }

    case WM_TIMER:
        OnMsgTimer(hwnd, wp);
        return 0;

    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_SCREENSAVE) {
            IdleDimReset();                // 屏保视为熄屏：清降暗态
            LASTINPUTINFO li{};
            li.cbSize = sizeof(li);
            g_saverInputBase = GetLastInputInfo(&li) ? li.dwTime : 0;
            g_saverTick = GetTickCount();
            SetTimer(g_msg, TMR_SAVER, 1000, nullptr);  // 轮询输入以判定屏保退出
            return 0;
        }
        break;

    case WM_SETTINGCHANGE:
        LoadTheme();
        AddTray();
        if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
        return 0;

    case WM_UPDATE:
        OnMsgUpdate(wp, lp);
        return 0;

    case WM_UPDATE_OK:
        OnMsgUpdateResult(lp, true);
        return 0;

    case WM_UPDATE_FAIL:
        OnMsgUpdateResult(lp, false);
        return 0;

    case NIN_BALLOONUSERCLICK:            // 更新气泡被点击 → 打开对应 Release 页
        OpenUpdatePage();
        return 0;

    case WM_DISPLAYCHANGE:
    case WM_POWERBROADCAST:
        OnMsgDisplayChange(hwnd, msg, wp);
        return TRUE;

    case WM_CLOSE:
        OnMsgClose();
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void RegisterClasses(){
    WNDCLASSEXW c{};
    c.cbSize = sizeof(c);
    c.hInstance = g_inst;
    c.lpfnWndProc = MsgProc;
    c.lpszClassName = kMsgClass;
    RegisterClassExW(&c);

    // 广播转发窗口：message-only 收不到系统广播，用顶层隐藏窗口转发给 g_msg
    WNDCLASSW bc{};
    bc.lpfnWndProc = [](HWND h, UINT m, WPARAM wp, LPARAM lp) -> LRESULT {
        if (m == WM_DISPLAYCHANGE || m == WM_POWERBROADCAST || m == WM_SETTINGCHANGE ||
            (m == WM_SYSCOMMAND && (wp & 0xFFF0) == SC_SCREENSAVE)) {
            // message-only 窗口收不到广播：主题/DPI 变化也经这里转给主消息窗口。
            // WM_SETTINGCHANGE 的 lParam 可能是系统地址空间里的字符串，转发时清空避免误读；
            // WM_SYSCOMMAND 的 lParam 同理，屏保广播一律清零。
            // 注意必须 SendMessage 不能 Post：WM_SETTINGCHANGE 是 sync-only 消息，
            // PostMessageW 直接失败（err=1159 ERROR_MESSAGE_SYNC_ONLY），v1.4.3 起转发从未真正送达。
            // 广播窗与 g_msg 同在主线程，SendMessage 是同线程直接调用，无死锁风险。
            bool clearLp = (m == WM_SETTINGCHANGE || m == WM_SYSCOMMAND);
            if (g_msg) SendMessageW(g_msg, m, wp, clearLp ? 0 : lp);
            return 0;
        }
        return DefWindowProcW(h, m, wp, lp);
    };
    bc.hInstance = g_inst;
    bc.lpszClassName = kBcastClass;
    RegisterClassW(&bc);

    c.lpfnWndProc = PanelProc;
    c.lpszClassName = kPanelClass;
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassExW(&c);

    c.lpfnWndProc = BadgeProc;                  // 任务栏贴片：双击靠 CS_DBLCLKS 生成 WM_LBUTTONDBLCLK
    c.lpszClassName = kBadgeClass;
    c.hCursor = LoadCursorW(nullptr, IDC_HAND);
    c.style = CS_DBLCLKS;
    RegisterClassExW(&c);
    c.style = 0;

    c.lpfnWndProc = BadgeInfoProc;              // 悬停读数：无底框文字，鼠标穿透
    c.lpszClassName = kBadgeInfoClass;
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassExW(&c);

    c.lpfnWndProc = [](HWND h, UINT m, WPARAM w, LPARAM l) -> LRESULT {
        if (m == WM_PAINT) { OnOsdPaint(h); return 0; }
        if (m == WM_ERASEBKGND) return 1;
        if (m == WM_TIMER) { ShowWindow(h, SW_HIDE); KillTimer(h, TMR_OSD_AUTOHIDE); return 0; }
        if (m == WM_LBUTTONDOWN) {            // 拖动浮窗：按住即可挪位置，期间暂停 1.4s 自动隐藏
            KillTimer(h, TMR_OSD_AUTOHIDE);
            g_osdDrag = true;
            g_osdAnchor = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
            SetCapture(h);
            return 0;
        }
        if (m == WM_MOUSEMOVE && g_osdDrag) {
            POINT pt = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
            ClientToScreen(h, &pt);
            SetWindowPos(h, nullptr, pt.x - g_osdAnchor.x, pt.y - g_osdAnchor.y, 0, 0,
                         SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOSIZE);
            return 0;
        }
        if (m == WM_LBUTTONUP && g_osdDrag) { // 释放：记录位置并恢复自动隐藏
            g_osdDrag = false;
            ReleaseCapture();
            RECT rc;
            GetWindowRect(h, &rc);
            g_osdPos = { rc.left, rc.top };
            RegPut(L"OsdX", (DWORD)rc.left);
            RegPut(L"OsdY", (DWORD)rc.top);
            SetTimer(h, TMR_OSD_AUTOHIDE, 1400, nullptr);
            return 0;
        }
        if (m == WM_CAPTURECHANGED) { g_osdDrag = false; return 0; }
        return DefWindowProcW(h, m, w, l);
    };
    c.lpszClassName = kOsdClass;
    c.hCursor = LoadCursorW(nullptr, IDC_SIZEALL);   // 可拖动暗示
    RegisterClassExW(&c);
}


// 开机自启时 Windows 的工作目录可能是 System32。lumen 目前不读相对路径文件，
// 仍统一切到 exe 所在目录，避免后续新增资源/配置读取时出现“双击能跑、自启退出”的差异。
static void SetExeDirectoryAsCwd(){
    std::vector<wchar_t> buf(32768);
    DWORD n = GetModuleFileNameW(nullptr, buf.data(), (DWORD)buf.size());
    if (!n || n >= buf.size()) return;
    std::wstring path(buf.data(), n);
    size_t p = path.find_last_of(L"\\/");
    if (p == std::wstring::npos || p == 0) return;
    path.resize(p == 2 && path[1] == L':' ? 3 : p);   // C:\lumen.exe → "C:\"
    SetCurrentDirectoryW(path.c_str());
}

static bool HasCmdArg(const wchar_t* name){
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return false;
    bool found = false;
    for (int i = 1; i < argc; ++i)
        if (_wcsicmp(argv[i], name) == 0) { found = true; break; }
    LocalFree(argv);
    return found;
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    g_inst = hInst;
    SetExeDirectoryAsCwd();
    const bool autostart = HasCmdArg(L"--autostart");
    g_logEnabled = HasCmdArg(L"--log");     // --log：调试输出到 OutputDebugStringW（tools/dbglisten.exe 抓取）
    LOGDBG(L"boot", L"start (autostart=%d, log=%d)", (int)autostart, (int)g_logEnabled);

    typedef BOOL(WINAPI* PFN_CTX)(HANDLE);
    auto setctx = (PFN_CTX)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"),
                                          "SetProcessDpiAwarenessContext");
    if (setctx) setctx((HANDLE)-4);

    HANDLE mtx = CreateMutexW(nullptr, TRUE, L"lumen.single.instance");
    if (mtx && GetLastError() == ERROR_ALREADY_EXISTS) {
        // 已有实例在跑：用户再次双击 exe 时唤起面板；开机自启则安静退出，不抢前台
        if (!autostart) {
            if (HWND prev = FindWindowW(kMsgClass, nullptr))
                PostMessageW(prev, WM_SHOW, 0, 0);
        }
        return 0;
    }

    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    CoInitializeSecurity(nullptr, -1, nullptr, nullptr, RPC_C_AUTHN_LEVEL_DEFAULT,
                         RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE, nullptr);

    GdiplusStartupInput gi;
    ULONG_PTR tok = 0;
    GdiplusStartup(&tok, &gi, nullptr);

    LoadConfig();
    RepairAutostart();     // 旧版 Run 值（无引号/无 --autostart）就地修正，只改指向当前 exe 的条目
    LoadTheme();
    RegisterClasses();

    g_msg = CreateWindowExW(0, kMsgClass, L"", 0, 0, 0, 0, 0,
                            HWND_MESSAGE, nullptr, hInst, nullptr);   // message-only：热键/托盘宿主
    if (!g_msg) return 1;
    CreateWindowExW(WS_EX_TOOLWINDOW, kBcastClass, L"", WS_POPUP, 0, 0, 0, 0,
                    nullptr, nullptr, hInst, nullptr);   // 隐藏顶层：接收 WM_POWERBROADCAST / WM_DISPLAYCHANGE

    AddTray();
    RegisterHotkeys();
    NotifyHotkeyFailures();
    SetTimer(g_msg, TMR_AUTO, 60000, nullptr);
    SetTimer(g_msg, TMR_HDR_POLL, 3000, nullptr);   // HDR 状态轮询
    SetTimer(g_msg, TMR_IDLE, 1000, nullptr);       // 静止自动降暗巡检（1s 一跳）
    SetTimer(g_msg, TMR_RAWZONE, 100, nullptr);     // 光标是否在任务栏区域 → 鼠标 Raw Input 按需装卸
    // 低级鼠标钩子不在这里装：它只在贴片可见期间存在（badge.cpp 的 BadgeMouseHookSync）。
    // 常驻的话，系统里每个鼠标事件都要先切进本线程跑一遍回调，而贴片默认是关的。
    g_winHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
                                nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT);

    WriterStart();
    if (!GammaActive()) ResetGammaAll();   // 归一遗留状态：上个实例被强杀时可能留下调暗的 ramp
    if (GammaActive()) {
        // 预热每屏 DC：HDR 下 CreateDCW 可能长时间阻塞，放在主线程启动阶段做一次
        std::vector<HMONITOR> hs;
        EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR h, HDC, LPRECT, LPARAM lp) {
            ((std::vector<HMONITOR>*)lp)->push_back(h); return TRUE;
        }, (LPARAM)&hs);
        for (HMONITOR h : hs) {
            MONITORINFOEXW mi{};
            mi.cbSize = sizeof(mi);
            if (GetMonitorInfoW(h, (MONITORINFO*)&mi)) DcCached(mi.szDevice);
        }
    }
    g_mons = Scan();
    ApplyNames(g_mons);
    // 启动就还原上次选中的屏。以前这一步只在开面板/重扫描时才做，于是在那之前一直是「全部显示器」：
    // 贴片读数、托盘滚轮作用的屏都和用户保存的选择对不上。
    MatchSavedSelection();
    AutoGammaSync();              // HDR 已开启则立即接管软件调光（模式 2）
    RestoreBrightness();          // 重启后恢复每台屏的上次亮度（结尾会按选择重算 g_val）
    ApplyAutoBrightness();
    RefreshNamesIfNeeded();      // 启动就把友好名取回来；放在亮度恢复之后，不和写入线程抢 WMI
    BadgeApplyEnabled();          // 任务栏数值贴片（可选，默认关；跟任务栏显隐）

    // 开机自启：登录瞬间显卡驱动/桌面可能还没就绪，首次枚举可能为空或只拿到一半。
    // 2.5s 后补一次；仍为空则每 3s 再试，最多 3 轮。手动启动且首扫正常时不打扰。
    s_startupMonsEmpty = g_mons.empty();
    if (autostart || s_startupMonsEmpty)
        SetTimer(g_msg, TMR_STARTUP_SCAN, 2500, nullptr);

    TriggerUpdateCheck(false);            // 启动 8s 后静默检测（24h 冷却）

    // --show：启动后直接展开面板；--settings：直接进设置页；--diag：复制诊断信息后退出
    if (wcsstr(GetCommandLineW(), L"--show")) PostMessageW(g_msg, WM_SHOW, 0, 0);
    if (wcsstr(GetCommandLineW(), L"--settings")) {
        g_wantSettings = true;
        PostMessageW(g_msg, WM_SHOW, 0, 0);
    }
    if (wcsstr(GetCommandLineW(), L"--diag")) {
        g_mons = Scan();
        ApplyNames(g_mons);
        CopyDiagnostics();
        PostQuitMessage(0);
    }

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }

    // 退出清理限时看门狗：清理段若卡死（驱动/DDC/GDI），3 秒后强制终结。
    // issue #1：v1.3.0 阻塞式 DDC 写入卡死 Writer，退出 join 永久等待 → 托盘已删、
    // 无窗口无界面，只剩「空线程进程」残留。看门狗保证任何卡死路径都不会留下进程。
    auto cleanupDone = std::make_shared<std::atomic<bool>>(false);
    std::thread([cleanupDone]() {
        for (int i = 0; i < 30 && !cleanupDone->load(); ++i) Sleep(100);
        if (!cleanupDone->load()) TerminateProcess(GetCurrentProcess(), 0);
    }).detach();

    WriterStop();
    JoinNameThreadForExit(); // 必须收掉异步 EDID 名称线程：joinable 的 std::thread 在静态析构时 abort
    RestoreRampsAll();       // 退出：把备份的原始 gamma LUT 写回
    OverlayCloseAll();
    UnregisterHotKey(g_msg, HK_UP);
    UnregisterHotKey(g_msg, HK_DOWN);
    if (g_mouseLL) UnhookWindowsHookEx(g_mouseLL);
    UnregisterHotKey(g_msg, HK_TOGGLE);
    RemoveTray();
    if (g_winHook) UnhookWinEvent(g_winHook);
    if (g_icon) DestroyIcon((HICON)g_icon);
    // 更新线程退出同步第二步：屏幕状态已全部还原，此时限时等待；超时则直接 ExitProcess，
    // 不让仍在阻塞的线程与 C++ 静态析构赛跑（托盘/钩子/网络都已在上面收掉，无残留）
    if (g_updateTh) {
        ULONGLONG t0 = GetTickCount64();
        DWORD w = WaitForSingleObject(g_updateTh, 2500);
        LOGDBG(L"exit", L"update thread wait ret=0x%lX elapsed=%lu ms",
               (unsigned long)w, (unsigned long)(GetTickCount64() - t0));
        if (w != WAIT_OBJECT_0) ExitProcess(0);
        CloseHandle(g_updateTh);
        g_updateTh = nullptr;
    }
    GdiplusShutdown(tok);
    CoUninitialize();
    cleanupDone->store(true);
    return 0;
}

