// lumen config — 配置：注册表读写、快捷键注册、静止自动降暗
#include "lumen.h"

#define IDLE_DIM_FLOOR 5     // 降暗下限（绝对 %），对应 snippet 的 max(0.05, ...)

int RegGet(const wchar_t* name, int def){
    HKEY k = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kCfgKey, 0, nullptr, 0, KEY_READ, nullptr, &k, nullptr) != ERROR_SUCCESS)
        return def;
    DWORD v = def, sz = sizeof(v), t = 0;
    RegQueryValueExW(k, name, nullptr, &t, (BYTE*)&v, &sz);
    RegCloseKey(k);
    return (int)v;
}

void RegPut(const wchar_t* name, int val){
    HKEY k = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kCfgKey, 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) != ERROR_SUCCESS)
        return;
    DWORD v = (DWORD)val;
    RegSetValueExW(k, name, 0, REG_DWORD, (BYTE*)&v, sizeof(v));
    RegCloseKey(k);
}

std::wstring RegGetStr(const wchar_t* name, const wchar_t* def){
    HKEY k = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kCfgKey, 0, nullptr, 0, KEY_READ, nullptr, &k, nullptr) != ERROR_SUCCESS)
        return def;
    wchar_t buf[512]{};
    DWORD sz = sizeof(buf) - sizeof(wchar_t), t = 0;
    std::wstring out = def;
    if (RegQueryValueExW(k, name, nullptr, &t, (BYTE*)buf, &sz) == ERROR_SUCCESS && t == REG_SZ)
        out = buf;
    RegCloseKey(k);
    return out;
}

void RegPutStr(const wchar_t* name, const std::wstring& val){
    HKEY k = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kCfgKey, 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) != ERROR_SUCCESS)
        return;
    RegSetValueExW(k, name, 0, REG_SZ, (const BYTE*)val.c_str(),
                   (DWORD)((val.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(k);
}

void RegDelStr(const wchar_t* name){
    HKEY k = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kCfgKey, 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) != ERROR_SUCCESS)
        return;
    RegDeleteValueW(k, name);   // 不存在时返回 ERROR_FILE_NOT_FOUND，忽略即可
    RegCloseKey(k);
}

void LoadConfig(){
    g_cfgAuto  = RegGet(L"AutoBrightness", 0);
    g_cfgDelay = std::max(10, std::min(200, RegGet(L"DdcDelay", 25)));
    g_cfgTheme = RegGet(L"ThemeMode", 0);
    g_cfgStart = RegGet(L"Autostart", 0);
    g_cfgStartH = std::max(0, std::min(23, RegGet(L"AutoStartH", 7)));
    g_cfgEndH   = std::max(0, std::min(23, RegGet(L"AutoEndH", 19)));
    g_dayPct    = std::max(0, std::min(100, RegGet(L"DayPct", 80)));
    g_nightPct  = std::max(0, std::min(100, RegGet(L"NightPct", 20)));
    if (g_cfgEndH <= g_cfgStartH) g_cfgEndH = std::min(23, g_cfgStartH + 1);
    g_hkUpMod  = (UINT)RegGet(L"HotUpMod", MOD_CONTROL);
    g_hkUpVk   = (UINT)RegGet(L"HotUpVk", VK_PRIOR);
    g_hkDownMod = (UINT)RegGet(L"HotDownMod", MOD_CONTROL);
    g_hkDownVk  = (UINT)RegGet(L"HotDownVk", VK_NEXT);
    g_hkShowMod = (UINT)RegGet(L"HotShowMod", MOD_CONTROL | MOD_ALT);
    g_hkShowVk  = (UINT)RegGet(L"HotShowVk", 'B');
    // 热键 Vk 合法域：0（未绑定）或 1..0xFE。0xFF 无对应扫描码、>0xFF 不是有效虚拟键；
    // 脏值直接回退默认键位，避免 RegisterHotKey 收到垃圾参数。
    { auto clampVk = [](UINT v, UINT def) { return (v <= 0xFE) ? v : def; };
      g_hkUpVk   = clampVk(g_hkUpVk,   VK_PRIOR);
      g_hkDownVk = clampVk(g_hkDownVk, VK_NEXT);
      g_hkShowVk = clampVk(g_hkShowVk, 'B'); }
    g_cfgSel    = RegGetStr(L"SelMonitor", L"");
    g_gammaDim = (int)RegGet(L"GammaDim", 2);
    if (g_gammaDim < 0 || g_gammaDim > 2) g_gammaDim = 0;
    g_wheelTray  = RegGet(L"WheelTray", 1) ? 1 : 0;
    g_wheelPanel = RegGet(L"WheelPanel", 1) ? 1 : 0;
    g_keyBright  = RegGet(L"KeyBright", 0) ? 1 : 0;
    g_ddcOff     = RegGet(L"DdcScreenOff", 0) ? 1 : 0;
    g_cfgBadge   = RegGet(L"TaskbarBadge", 0) ? 1 : 0;
    g_setFold = RegGet(L"SetFold", 0) & 0x1F;  // 分组折叠状态：原有 bit0..3 含义不变，新增 bit4 亮度与显示
    g_idleDim = RegGet(L"IdleDim", 1) ? 1 : 0;   // 静止自动降暗，默认开
    { int m = (int)RegGet(L"IdleDimMin", 2);  g_idleDimMin = (m >= 1 && m <= 60) ? m : 2; }
    { int p = (int)RegGet(L"IdleDimPct", 40); g_idleDimPct = (p >= 10 && p <= 90) ? p : 40; }
    g_osdPos.x = (int)RegGet(L"OsdX", (DWORD)-1);   // 屏幕坐标可为负（副屏在主屏左侧），-1 = 未拖过
    g_osdPos.y = (int)RegGet(L"OsdY", (DWORD)-1);
    if (g_osdPos.x < 0 || g_osdPos.y < 0) { g_osdPos.x = -1; g_osdPos.y = -1; }
    g_movedPos.x = (int)RegGet(L"PanelX", (DWORD)-1);   // 面板记忆位置：拖动结束持久化，打开时越出工作区则收回
    g_movedPos.y = (int)RegGet(L"PanelY", (DWORD)-1);
    if (g_movedPos.x < 0 || g_movedPos.y < 0) { g_movedPos.x = -1; g_movedPos.y = -1; }
    g_moved = (g_movedPos.x >= 0 && g_movedPos.y >= 0);
    int st = RegGet(L"Step", 5);
    g_step = (st == 1 || st == 2 || st == 5 || st == 10) ? st : 5;
    g_fontPct = RegGet(L"FontPct", 100);
    if (g_fontPct < 90 || g_fontPct > 110 || g_fontPct % 10) g_fontPct = 100;   // 90–110%，120% 会标签压数值
    g_fontScale = g_fontPct / 100.0f;
    ApplyLang();
}

std::wstring KeyName(UINT vk){
    UINT sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    LONG l = (LONG)(sc << 16);
    if (vk == VK_PRIOR || vk == VK_NEXT || vk == VK_UP || vk == VK_DOWN ||
        vk == VK_HOME || vk == VK_END || vk == VK_INSERT || vk == VK_DELETE)
        l |= (1 << 24);
    wchar_t buf[64]{};
    if (GetKeyNameTextW(l, buf, 64) > 0) return buf;
    swprintf(buf, 64, L"VK%u", vk);
    return buf;
}

std::wstring ModName(UINT m){
    std::wstring s;
    if (m & MOD_CONTROL) s += L"Ctrl+";
    if (m & MOD_ALT)     s += L"Alt+";
    if (m & MOD_SHIFT)   s += L"Shift+";
    return s;
}

std::wstring HotkeyText(UINT mod, UINT vk){ return ModName(mod) + KeyName(vk); }

void UnbindHotkey(int slot){
    TouchPageCache();
    if (!g_msg) return;
    UINT* pVk = (slot == 1) ? &g_hkUpVk  : (slot == 2) ? &g_hkDownVk  : &g_hkShowVk;
    int id = (slot == 1) ? HK_UP : (slot == 2) ? HK_DOWN : HK_TOGGLE;
    const wchar_t* base = (slot == 1) ? L"HotUp" : (slot == 2) ? L"HotDown" : L"HotShow";
    UnregisterHotKey(g_msg, id);
    *pVk = 0;
    RegPut((std::wstring(base) + L"Vk").c_str(), 0);
    g_hkMsg = 0;
}

void ApplyHotkey(int slot, UINT mod, UINT vk){
    TouchPageCache();                        // 快捷键 pill 文本变化
    if (!g_msg) return;
    UINT* pMod = (slot == 1) ? &g_hkUpMod : (slot == 2) ? &g_hkDownMod : &g_hkShowMod;
    UINT* pVk  = (slot == 1) ? &g_hkUpVk  : (slot == 2) ? &g_hkDownVk  : &g_hkShowVk;
    int id = (slot == 1) ? HK_UP : (slot == 2) ? HK_DOWN : HK_TOGGLE;
    const wchar_t* base = (slot == 1) ? L"HotUp" : (slot == 2) ? L"HotDown" : L"HotShow";
    UINT oldMod = *pMod, oldVk = *pVk;

    UnregisterHotKey(g_msg, id);
    if (vk == 0) { *pVk = 0; RegPut((std::wstring(base) + L"Vk").c_str(), 0); g_hkMsg = 0; return; }
    if (RegisterHotKey(g_msg, id, mod, vk)) {
        *pMod = mod; *pVk = vk;
        RegPut((std::wstring(base) + L"Mod").c_str(), (int)mod);
        RegPut((std::wstring(base) + L"Vk").c_str(), (int)vk);
        g_hkMsg = 0;
    } else {
        RegisterHotKey(g_msg, id, oldMod, oldVk);
        g_hkMsg = 1;
    }
}

void RegisterHotkeys(){
    // Vk=0 = 用户主动取消绑定，不注册也不报占用
    if (g_hkUpVk   && !RegisterHotKey(g_msg, HK_UP,     g_hkUpMod,   g_hkUpVk))   g_hkFail |= 1;
    if (g_hkDownVk && !RegisterHotKey(g_msg, HK_DOWN,   g_hkDownMod, g_hkDownVk)) g_hkFail |= 2;
    if (g_hkShowVk && !RegisterHotKey(g_msg, HK_TOGGLE, g_hkShowMod, g_hkShowVk)) g_hkFail |= 4;
}

void NotifyHotkeyFailures(){
    if (!g_hkFail || !g_tray) return;
    std::wstring t;
    wchar_t b[192];
    if ((g_hkFail & 1) && g_hkUpVk)   { swprintf(b, 192, tr(S_OCCUPFMT), tr(S_UP), HotkeyText(g_hkUpMod, g_hkUpVk).c_str());   t += b; t += L"\n"; }
    if ((g_hkFail & 2) && g_hkDownVk) { swprintf(b, 192, tr(S_OCCUPFMT), tr(S_DOWN), HotkeyText(g_hkDownMod, g_hkDownVk).c_str()); t += b; t += L"\n"; }
    if ((g_hkFail & 4) && g_hkShowVk) { swprintf(b, 192, tr(S_OCCUPFMT), tr(S_SHOWPILL), HotkeyText(g_hkShowMod, g_hkShowVk).c_str()); t += b; }
    while (!t.empty() && t.back() == L'\n') t.pop_back();
    g_nid.uFlags |= NIF_INFO;
    wcsncpy(g_nid.szInfo, t.c_str(), 255);  g_nid.szInfo[255] = 0;
    wcsncpy(g_nid.szInfoTitle, L"lumen", 63); g_nid.szInfoTitle[63] = 0;
    g_nid.dwInfoFlags = NIIF_WARNING;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
    g_nid.uFlags &= ~NIF_INFO;      // 还原标志：之后的 NIM_MODIFY 不再携带气泡
    g_hkFail = 0;
}

void IdleDimReset(){
    // 三个调用点（熄屏/睡眠唤醒/屏保）语义一致：立即离开降暗态，进行中的降暗或恢复 ramp
    // 都必须终止——否则标志已清但 ramp 继续跑：恢复 ramp 把 WM_DISPLAYCHANGE 的
    // RestoreBrightness 回弹到中间值，降暗 ramp 则无人再发起恢复、继续压暗到底（issue #15）。
    g_idleDimmed = false;
    if (g_autoRamp) AutoRampStop();
}

int dimPctOf(int base){                        // 降暗目标 = 当前使用亮度(base) × g_idleDimPct%，下限 5%
    int t = base * g_idleDimPct / 100;
    return t < IDLE_DIM_FLOOR ? IDLE_DIM_FLOOR : t;
}

// 手柄活跃探测（issue #15 追加）：GetLastInputInfo 只统计键鼠，XInput 手柄（Xbox / 盖世小鸡
// 等接收器模式）不产生键鼠输入也不产生 Raw Input，纯手柄操作时会被误判为空闲而降暗。
// 这里每秒轮询最多 4 个 XInput 手柄，把「有意义输入」（按键按下 / 摇杆超死区 / 扳机超阈值）
// 视作活跃。动态加载 xinput DLL（不引入链接依赖），系统缺失或无任何手柄时返回 false，
// 行为退化为纯键鼠判定。轮询仅在静止降暗开启时进行（IdleDimTick 每秒一次，开销可忽略）。
bool XInputPadActive(){
    typedef DWORD (WINAPI *XInputGetStateFn)(DWORD, void*);
    static HMODULE s_xinput = nullptr;
    static XInputGetStateFn s_getState = nullptr;
    static bool s_tried = false;
    if (!s_tried) {
        s_tried = true;
        // 优先新版；仅从系统目录加载，避免工作目录中的同名 DLL 被意外带入。
        const wchar_t* dlls[] = { L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll" };
        for (auto* name : dlls) {
            s_xinput = LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            if (s_xinput) {
                s_getState = (XInputGetStateFn)(void*)GetProcAddress(s_xinput, "XInputGetState");
                if (s_getState) break;
                FreeLibrary(s_xinput);
                s_xinput = nullptr;
            }
        }
    }
    if (!s_getState) return false;

    // XINPUT_GAMEPAD 布局（16 字节）：wButtons 后依次是左右扳机、左右摇杆（小端，有符号短整型）
    struct PadState { DWORD packet; struct { WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; } pad; };
    const SHORT kStickDead = 10000;   // 摇杆死区（±32768 量程）：略大于 XInput 默认死区，过滤漂移
    const BYTE  kTriggerMin = 40;     // 扳机阈值（0–255）
    for (DWORD i = 0; i < 4; ++i) {
        PadState st{};
        if (s_getState(i, &st) != 0) continue;   // ERROR_DEVICE_NOT_CONNECTED 等：跳过
        if (st.pad.buttons != 0) return true;     // 任意按键按下
        if (st.pad.lt > kTriggerMin || st.pad.rt > kTriggerMin) return true;
        auto overDead = [](SHORT v){ return v > kStickDead || v < -kStickDead; };
        if (overDead(st.pad.lx) || overDead(st.pad.ly) ||
            overDead(st.pad.rx) || overDead(st.pad.ry)) return true;
    }
    return false;
}

// 全屏窗口（视频/游戏）检查：前台窗口盖满所在显示器即视为忙碌，不降暗
static bool ForegroundFullscreen(){
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    RECT wr{};
    if (!GetWindowRect(fg, &wr)) return false;
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST), &mi)) return false;
    return wr.left <= mi.rcMonitor.left && wr.top <= mi.rcMonitor.top &&
           wr.right >= mi.rcMonitor.right && wr.bottom >= mi.rcMonitor.bottom;
}

// 静止自动降暗（TMR_IDLE 每秒巡检）：无操作满 g_idleDimMin 分钟降到基准的
// g_idleDimPct（下限 5%），一有操作 2s 平滑回基准。基准 = g_val（手动与定时调亮的共同目标）；
// 定时调亮在压暗期间更新基准时经 ApplyAutoBrightness 的 g_idleDimmed 分支重写压暗值，
// 硬件保持暗态不闪跳。压暗态的写入也走 Post → Writer，与 DDC 节流/单屏偏移同源。
// 「操作」= 键鼠（GetLastInputInfo）或手柄（XInputPadActive）任一活跃，合并成单一时间戳
// g_idleActivityTick 判定空闲——手柄活跃既能阻止降暗触发，也能像键鼠一样触发恢复。
void IdleDimTick(){
    if (!g_idleDim || g_screenOff || !g_tray) return;
    LASTINPUTINFO li{};
    li.cbSize = sizeof(li);
    if (!GetLastInputInfo(&li)) return;
    DWORD now = GetTickCount();
    // 手柄活跃并入活跃时间戳：与键鼠 dwTime 取较新者。手柄轮询每秒一次，活跃时刻精度 1s 足够。
    DWORD lastActivity = li.dwTime;
    if (XInputPadActive()) g_idleActivityTick = now;
    lastActivity = LatestActivityTick(lastActivity, g_idleActivityTick);
    lastActivity = LatestActivityTick(lastActivity, g_idleResumeTick);
    DWORD idle = now - lastActivity;
#ifdef LUMEN_IDLE_TEST
    const DWORD after = 20000;                        // 测试构建：无操作 20s 即降暗
#else
    const DWORD after = (DWORD)g_idleDimMin * 60000u;
#endif
    if (!g_idleDimmed) {
        if (idle < after) return;
        if (g_saverTick || g_autoRamp) return;            // 屏保/自动亮度过渡中不插手
        if (ForegroundFullscreen()) return;
        int target = dimPctOf(g_val);
        if (target >= g_val) return;                      // 已经够暗
        g_idleResumeTick = 0;
        g_dimBase = g_val;
        g_dimTarget = target;
        LOGDBG(L"idle", L"DIM start base=%d target=%d val=%d", g_dimBase, g_dimTarget, g_val);
        g_idleDimmed = true;
        StartAutoRamp(g_dimBase, g_dimTarget, AUTO_RAMP_TICKS);   // 5s 平滑降暗
    } else {
        if (idle < 2000) {                                // 键鼠动了 → 恢复
            g_idleDimmed = false;
            g_idleExitTick = GetTickCount();
            // 无条件回基准：旧条件（g_autoRamp || g_val == g_dimTarget）会在基准于压暗期间被
            // 定时切换/手动调节改过、而巡检尚未同步的窗口里整体跳过恢复，亮度死在暗态（issue #15）。
            // g_dimBase 已保证与 g_val 同步（IdleDimTick 的"基准被改"分支 + Post 用户分支），
            // 因此这里无条件启动过渡是收敛的；过渡期间用户再动 → Post 会取消 ramp 尊重手动值。
            // 注意不能用 g_val == g_dimBase 早退：定时调亮分支只改内存基准不写硬件（Last_ 也保持
            // 旧基准），早退会让硬件停在压暗值。from==to 时 ramp 中间步自然跳过写入，仅收尾
            // Post(g_dimBase) 一次同值 DDC 事务，保证收敛且 Last_ 刷新为最新基准。
            LOGDBG(L"idle", L"RESTORE start base=%d target=%d val=%d", g_dimBase, g_dimTarget, g_val);
            StartAutoRamp(g_val, g_dimBase, 10);          // 2s 平滑回基准（顺带停掉未完的降暗过渡）
            return;
        }
        // 「基准被改 → 重新压暗」只在 ramp 未运行时判定。降暗/恢复 ramp 期间 g_val 每 tick
        // 都在被 ramp 自己改成中间值，此时 g_val != g_dimTarget 是 ramp 的正常中间态，不是
        // 「用户改了基准」——若在这里把 g_dimBase 覆盖成 ramp 中间值，降暗到底后基准就退化
        // 成压暗值，恢复时 StartAutoRamp 变成 from==to 空转，硬件永远不动（issue #15 v1.6.3
        // 仍复现的根因之一，与 Post() 里的污染同源）。ramp 期间基准已在启动时锁定，无需同步。
        if (!g_autoRamp && g_val != g_dimTarget) {        // 无输入且基准真被外部改（定时调亮等）：重新压暗
            g_dimBase = g_val;
            g_dimTarget = dimPctOf(g_dimBase);
            Post(g_dimTarget, BrightnessWriteKind::Ramp); // 压暗值不落 Last_（同降暗收尾语义）
        }
    }
}

void QueueHotkey(int slot, UINT mod, UINT vk){
    g_pendSlot = slot;
    g_pendMod = mod;
    g_pendVk = vk;
    if (g_hwnd) SetTimer(g_hwnd, TMR_PEND_HOTKEY, 220, nullptr);
}

bool HotkeyValid(UINT mod, UINT vk){
    if (vk == VK_ESCAPE) return false;
    return (mod & (MOD_CONTROL | MOD_ALT)) != 0;
}

void StopCapture(){
    TouchPageCache();                        // 录制 pill 文本变化
    g_capSlot = 0;
    if (g_kbHook) { UnhookWindowsHookEx(g_kbHook); g_kbHook = nullptr; }
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

LRESULT CALLBACK LowLevelKey(int code, WPARAM wp, LPARAM lp){
    if (code == HC_ACTION && g_capSlot) {
        auto* k = (KBDLLHOOKSTRUCT*)lp;
        UINT vk = k->vkCode;
        bool down = (wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN);
        bool isCtrl = (vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL);
        bool isAlt  = (vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU);
        bool isSh   = (vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT);
        bool isWin  = (vk == VK_LWIN || vk == VK_RWIN);

        if (isCtrl || isAlt || isSh || isWin) {
            if (down) {
                if (isCtrl) g_hookMod |= MOD_CONTROL;
                if (isAlt)  g_hookMod |= MOD_ALT;
                if (isSh)   g_hookMod |= MOD_SHIFT;
                if (isWin)  g_hookMod |= MOD_WIN;
            } else {
                if (isCtrl) g_hookMod &= ~MOD_CONTROL;
                if (isAlt)  g_hookMod &= ~MOD_ALT;
                if (isSh)   g_hookMod &= ~MOD_SHIFT;
                if (isWin)  g_hookMod &= ~MOD_WIN;
            }
        } else if (down) {
            if (vk == VK_ESCAPE) {
                int slot = g_capSlot;
                StopCapture();
                UnbindHotkey(slot);      // issue #9：Esc 解除绑定，释放系统热键占用
            } else if (HotkeyValid(g_hookMod, vk)) {
                int slot = g_capSlot;
                UINT mod = g_hookMod;
                StopCapture();
                QueueHotkey(slot, mod, vk);
                if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
            } else if (g_hwnd) {
                g_hkMsg = 2;
                SetTimer(g_hwnd, TMR_HK_MSG, 2200, nullptr);
                InvalidateRect(g_hwnd, nullptr, FALSE);
            }
        }
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

void StartCapture(int slot){
    TouchPageCache();
    g_capSlot = slot;
    g_hkMsg = 0;
    g_hookMod = 0;
    // 无条件重装钩子：LL 钩子被系统静默摘除后（回调超时的经典行为，UI 线程忙时发生），
    // 旧句柄还在、回调却永不再触发，"if (!g_kbHook)" 会一直复用死钩子——
    // 表现为录制只剩面板 WM_KEYDOWN 兜底路径，Alt 组合（WM_SYSKEYDOWN）录不进。
    if (g_kbHook) { UnhookWindowsHookEx(g_kbHook); g_kbHook = nullptr; }
    g_kbHook = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKey, g_inst, 0);
    g_hookDead = (g_kbHook == nullptr);
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

// 统一的 Run 命令：exe 路径必须带引号（路径可能含空格），并带 --autostart 标记，
// 启动后据此进入“开机路径”的延迟枚举分支；旧版写入的裸路径由 RepairAutostart 就地修正。
static std::wstring AutostartCommand(){
    wchar_t path[32768]{};
    DWORD n = GetModuleFileNameW(nullptr, path, 32768);
    if (!n || n >= 32768) return L"";
    return L"\"" + std::wstring(path, n) + L"\" --autostart";
}

void ApplyAutostart(bool on){
    HKEY k = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
            0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS)
        return;
    if (on) {
        std::wstring cmd = AutostartCommand();
        if (cmd.empty()) { RegCloseKey(k); return; }
        RegSetValueExW(k, L"lumen", 0, REG_SZ, (BYTE*)cmd.c_str(),
                       (DWORD)((cmd.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(k, L"lumen");
    }
    RegCloseKey(k);
}

// 旧版本（或手工）写入的 Run 值可能没有引号、也没有 --autostart。
// 只在值指向“当前 exe”时修正，避免开发副本运行时把用户的正式自启路径改到开发目录。
void RepairAutostart(){
    if (RegGet(L"Autostart", 0) == 0) return;

    HKEY k = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
            0, KEY_QUERY_VALUE | KEY_SET_VALUE, &k) != ERROR_SUCCESS)
        return;

    wchar_t raw[32768]{};
    DWORD sz = sizeof(raw), type = 0;
    if (RegQueryValueExW(k, L"lumen", nullptr, &type, (BYTE*)raw, &sz) == ERROR_SUCCESS &&
        type == REG_SZ) {
        std::wstring val(raw);
        std::wstring target;
        bool quoted = !val.empty() && val[0] == L'"';
        if (quoted) {
            size_t e = val.find(L'"', 1);
            if (e != std::wstring::npos) target = val.substr(1, e - 1);
        } else {
            size_t sp = val.find(L' ');
            target = val.substr(0, sp == std::wstring::npos ? val.size() : sp);
        }

        wchar_t cur[32768]{};
        DWORD n = GetModuleFileNameW(nullptr, cur, 32768);
        std::wstring cmd = AutostartCommand();
        bool same = n > 0 && n < 32768 && !target.empty() && _wcsicmp(target.c_str(), cur) == 0;
        if (!same && !quoted && n > 0 && n < 32768) {
            // 旧值未加引号且路径内含空格：按“当前 exe 全路径 + 空白/结尾”匹配，避免误判
            std::wstring curPath(cur, n);
            same = val.size() >= curPath.size() &&
                   _wcsnicmp(val.c_str(), curPath.c_str(), curPath.size()) == 0 &&
                   (val.size() == curPath.size() || iswspace(val[curPath.size()]));
        }
        if (same && !cmd.empty() && val != cmd) {
            RegSetValueExW(k, L"lumen", 0, REG_SZ, (BYTE*)cmd.c_str(),
                           (DWORD)((cmd.size() + 1) * sizeof(wchar_t)));
        }
    }
    RegCloseKey(k);
}

