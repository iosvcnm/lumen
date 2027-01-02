// lumen globals — 全局变量定义
#include "lumen.h"

// ---------------------------------------------------------------- 极简调试日志
// 默认关闭（零开销）；--log 启动参数开启后走 OutputDebugStringW（配合 tools/dbglisten.exe）。
bool g_logEnabled = false;
void LogDbgV(const wchar_t* tag, const wchar_t* fmt, va_list ap){
    if (!g_logEnabled) return;
    wchar_t msg[512];
    _vsnwprintf(msg, 511, fmt, ap);
    msg[511] = 0;
    wchar_t line[576];
    _snwprintf(line, 575, L"[lumen][%ls] %ls\n", tag, msg);
    line[575] = 0;
    OutputDebugStringW(line);
}

// ---------------------------------------------------------------- 状态

HINSTANCE g_inst = nullptr;
HWND      g_msg = nullptr;
HWND      g_hwnd = nullptr;
HWND      g_osd = nullptr;
POINT g_osdPos = { -1, -1 };   // 记忆的 OSD 位置（屏幕坐标）；负值 = 未拖过，默认右上
bool  g_osdDrag = false;       // OSD 拖动中：暂停自动隐藏，ShowOsdNow 不重定位
POINT g_osdAnchor{};           // 拖动锚点（客户区坐标）
bool      g_tray = false;
NOTIFYICONDATAW g_nid{};
int       g_dpi = 96;
DWORD     g_panelBorn = 0;
bool      g_dragging = false;
bool      g_menuOpen = false;
int       g_menuHover = -1;
bool      g_renaming = false;   // 重命名流程（右键菜单 + 内联编辑框）进行中：禁止自动隐藏面板
HANDLE    g_icon = nullptr;

std::vector<Mon> g_mons;
int  g_sel = -1;
std::wstring g_cfgSel;   // 上次选中的显示器键，空 = 全部 / ALL
int  g_val = 50;
bool g_dark = false;
std::atomic<bool> g_fail{false};
std::atomic<bool> g_failDdc{false};

int  g_cfgAuto = 0, g_cfgDelay = 25, g_cfgTheme = 0, g_cfgStart = 0;
int  g_idleDim = 1;             // 静止自动降暗开关（注册表 IdleDim，默认开）
int  g_idleDimMin = 2;          // 触发降暗的无操作分钟数（1–60，默认 2）
int  g_idleDimPct = 40;         // 降暗至：当前使用亮度的百分比（10–90，默认 40）
bool g_idleDimmed = false;      // 当前处于静止降暗态
DWORD g_idleExitTick = 0;       // 最近一次退出降暗的时刻（0 = 从未/久远）：HDR 轮询刷新后判断是否需要补一次重放
DWORD g_idleActivityTick = 0;   // 键鼠或手柄的最后活跃时刻（GetTickCount）：手柄活跃时刷新，0 = 尚未观测
DWORD g_idleResumeTick = 0;     // 新进程或唤醒后：不继承上一会话的空闲时长，重新计时
int  g_dimBase = 0;             // 降暗前基准亮度（恢复目标）
int  g_dimTarget = 0;           // 降暗目标亮度
// 自动亮度打开时的缓升过渡：从当前亮度 5 秒滑到目标（200ms 一 tick，25 步），手动调节立即取消
bool g_autoRamp = false;       // 过渡进行中（timer 7，200ms 一 tick）
bool g_autoEngaged = false;    // 自动亮度处于生效状态（0→1 的那一次 Apply 才启动过渡）
int  g_rampTicks = AUTO_RAMP_TICKS;   // 当前过渡的 tick 数（静止降暗恢复用 10=2s）
int  g_autoFrom = 0, g_autoTo = 0, g_autoTick = 0;
int  g_cfgStartH = 7, g_cfgEndH = 19;
int  g_dayPct = 80, g_nightPct = 20;   // 到点后的目标亮度：日间 / 夜间
int  g_page = 0;   // 0 主面板 1 设置页
int  g_subScroll = 0;   // 子页（设置/校准）内容滚动偏移：逻辑 px，向下为正；页高固定 570，内容超出时滚动
bool g_wantSettings = false;   // 首次建窗时直接进设置页
int  g_setFold = 0;            // 设置页分组折叠位：bit0 通用 / bit1 快捷键 / bit2 鼠标与键盘 / bit3 关于 / bit4 亮度与显示
int  g_setHeaderHover = -1;    // 设置页悬停的分组标题（-1 无）
bool g_ghHover = false;        // 设置页底部 GitHub 卡片按钮悬停
bool g_updateHover = false;    // 关于组「检查更新」按钮悬停
std::wstring g_remoteVer;        // 检测到的远端版本（无 v 前缀），空 = 未发现更新
std::atomic<bool> g_updateChecking{false};
UpdateBtnState g_updateBtnState = UpdateBtnState::Idle;
bool g_updateCheckManual = false;
ULONG_PTR g_updateCheckSeq = 0;
int g_updateLastCheckAt = 0;     // 上次检查完成时刻（unix 秒）
UINT g_hkUpMod = MOD_CONTROL, g_hkUpVk = VK_PRIOR;
UINT g_hkDownMod = MOD_CONTROL, g_hkDownVk = VK_NEXT;
UINT g_hkShowMod = MOD_CONTROL | MOD_ALT, g_hkShowVk = 'B';
int  g_capSlot = 0, g_hkMsg = 0;  // g_hkMsg: 0 无 / 1 被占用 / 2 需含 Ctrl 或 Alt
int  g_hover = -1;          // 0 胶囊，1..4 快捷按钮
int  g_pressIdx = -1;       // 按下态：0 胶囊 / 1..4 圆形按钮（仅视觉，动作仍在 mouse-down 触发）
bool g_screenOff = false;                // 熄屏状态：true = 已对选中屏幕发送关闭指令
DWORD g_offAt = 0;                       // 熄屏时刻，3 秒宽限期内忽略输入，防止误触把屏幕点回来
DWORD g_offInputBase = 0;                // 熄屏那一刻的「最后输入时间」，之后只有变化才算新输入
bool g_moved = false;                    // 用户拖动过面板：切页与跨开关都保持位置（注册表 PanelX/PanelY）
POINT g_movedPos{};                      // 拖动后的窗口左上角（屏幕坐标），负值 = 未拖过
// —— 子页双层缓存（滚动/重绘优化）：chrome=卡片+页眉，content=各行控件 ——
// 滚动只是 content 位图的源偏移搬运；chrome 在主题/语言/尺寸变化时重建，content 在内容变化时重建。
// 呈现目标直接是 ULW 的 PARGB DIB（尺寸变化才重建），省掉每帧位图分配与整幅 memcpy。常驻内存 +约 2MB。
Bitmap* g_chromeBmp = nullptr;
int     g_chromeW = 0, g_chromeH = 0, g_chromePage = -1;
Bitmap* g_cntBmp = nullptr;
int     g_cntW = 0, g_cntH = 0, g_cntPage = -1;
bool    g_pageCacheDirty = true;
// 主面板静态层缓存：背景 / 底座台阶 / 轨道槽 / 旋钮环 / 中心盘与图标。
// 只在窗口尺寸、DPI、浅深主题变化时重建；拖拽与滚轮每帧只画动态层。
Bitmap* g_baseBmp   = nullptr;
int     g_baseW     = 0, g_baseH = 0;
float   g_baseK     = 0.f;
bool    g_baseDark  = false;
bool    g_baseDirty = true;
Bitmap* g_presBmp = nullptr;      // 包装 ULW DIB 的 GDI+ 画布
HDC     g_presDC = nullptr;
HBITMAP g_presDIB = nullptr;
int     g_presW = 0, g_presH = 0;
bool    g_scrollAnim = false;     // 滚轮缓动进行中（timer 8 @16ms）
int     g_scrollTo = 0;
bool    g_scrollDrag = false;     // 滚动条拖动中（点按/拖动 thumb 直接跳转）
bool    g_hdrWlDrag = false;      // 设置页 HDR 内容亮度滑块拖动中
int     g_hdrWlDragNits = 0;      // 拖动中的临时尼特值
std::vector<std::wstring> g_offDevs;     // 已熄屏的外接 DDC 设备（\\.\DISPLAYn）
std::vector<int> g_offSaved;             // 与 g_offDevs 对应的熄屏前亮度快照（百分比）
bool g_offAll = false;                   // 是否同时广播 SC_MONITORPOWER（内置屏 / 「全部显示器」兜底）
std::atomic<bool> g_restoring{false};    // 恢复线程防重入
Pal g_pal;
NeuPal g_neu;

// 用户字体缩放（设置页「字体大小」90–120%）：所有 GDI+ 字号经 FS() 放大，行高不变（余量足够）
int   g_fontPct = 100;
float g_fontScale = 1.0f;
// ---------------------------------------------------------------- 多语言（0 跟随系统 / 1 中文 / 2 English）
int g_lang = 0;
int g_langPref = 0;   // 注册表原始偏好（0 未解析），g_lang 是 ApplyLang 解析后的实际语言
int g_step = 5;       // 滚轮/热键步长，可调 1/2/5/10
int g_wheelTray = 1, g_wheelPanel = 1;   // 鼠标设置：托盘图标 / 打开面板时滚轮调节亮度
int g_keyBright = 0;                     // 键盘 HID 亮度键（Consumer 0x6F/0x70），默认关
int g_ddcOff = 0;                        // 精确熄屏（DDC 0xD6）开关，默认关——MStar 方案显示器有永久损坏 OSD 的已知固件缺陷（issue #6）
unsigned long long g_lastKeyTick = 0;    // 亮度键去抖（按住键 auto-repeat ~30/s）
int g_gammaDim = 2;   // 软件调光：0 关 / 1 始终开启 / 2 HDR 下自动（默认）
bool g_gammaEngaged = false;    // 自动模式已被触发（运行时状态：HDR 关闭自动解除，不写注册表）
std::map<std::wstring, SdrTarget> g_sdrTargets;   // 每个显示目标的 SDR 白电平锚点（RefreshHdrFlags 刷新）
std::atomic<bool> g_sdrUsed{false};                 // 诊断：最近一次 HDR 写入是否走了 SDR 白电平
std::atomic<bool> g_sdrOverlay{false};             // SDR 触底后遮罩补暗生效中
DWORD g_dispChangeTick = 0;        // 最近一次显示模式切换（HDR 开关等）
DWORD g_saverTick = 0;             // 屏保启动时刻（0 = 不在屏保/尚未确认退出）
DWORD g_saverInputBase = 0;        // 进入屏保时的最后输入时间戳（用于判定退出）
std::atomic<bool> g_gammaDead{false}; // HDR 下 gamma LUT 不生效（读回校验失败）→ 全区间遮罩
std::atomic<bool> g_hdrAny{false};    // 任一活动显示路径处于 Windows HDR（屏被 Scan 丢弃时兜底）
std::atomic<ULONG> g_hdrAnyWl{0};    // 上述路径的 SDR 白电平（提示行 / 基准补偿兜底）
bool g_hdrSwitching = false;         // 主面板 HDR 按钮切换中：防连点锁定，TMR_RESCAN 完成后解除

// ---- 任务栏数值贴片（可选）：无底框；静止=日/夜小图标，悬停上方=设备名+数值 ----
int  g_cfgBadge = 0;               // 注册表 TaskbarBadge，默认关
HWND g_badge = nullptr;            // 图标窗口（ULW 逐像素透明）
HWND g_badgeInfo = nullptr;        // 悬停读数窗口（同样无底框）
int  g_badgeDpi = 96;
bool g_badgeShown = false;
bool g_badgeHovered = false;       // 指针在图标上：显示任务栏同款选中框
bool g_badgeInfoShown = false;
int  g_badgeDrawnPhase = -1;       // 0 夜 / 1 日；-1 未绘制
bool g_badgeDrawnDark = false;
std::wstring g_badgeInfoKey;       // 已绘制的悬停文本键（名称+数值+亮暗）
RECT g_badgeRect{};                // 图标屏幕矩形（悬停读数定位用）
RECT g_badgeTaskbarRect{};         // 任务栏当前矩形（读数放在任务栏外，避免被任务栏压住）
int  g_badgeEdge = 3;              // 0 左 / 1 上 / 2 右 / 3 下
DWORD g_badgeSlowTick = 0;         // 500ms 慢项（主题/设备名/读数文本）上次检查
DWORD g_badgeHoverSince = 0;       // 指针进入图标的时间（0=不在图标上；悬停靠轮询，不依赖命中）
DWORD g_badgeLastClick = 0;        // 双击判定：上一次按下的时间/位置
POINT g_badgeLastClickPt{};

unsigned g_hkFail = 0;   // 位 1/2/4：上调/下调/呼出 注册失败（被占用）

// 热键录制：低级键盘钩子只观察不吞键，焦点不在本程序时也能捕获；
// 面板自身的 WM_KEYDOWN 作为第二条路径，钩子已处理时 g_capSlot 已清零，不会重复生效。
HHOOK g_kbHook = nullptr;
bool  g_hookDead = false;   // 最近一次录制钩子安装失败（兜底：面板聚焦时仍可录入）
UINT  g_hookMod = 0;
int   g_pendSlot = 0;
UINT  g_pendMod = 0, g_pendVk = 0;
std::vector<RampBak> g_rampBak;

// 在原始 LUT 上乘系数，保留校色曲线；没有备份时才退回恒等 ramp
// 每屏 DC 只建一次并复用：HDR 模式下 CreateDCW/DeleteDC 可能永久阻塞，
// 反复创建会把写入线程卡死，后续调节全部被跳过。
std::map<std::wstring, HDC> g_dcCache;
std::vector<DimWnd> g_dims;

std::atomic<long long> g_verifyDeadUntil{0};   // 假成功设备冷却：读回不符且重试仍失败后 5s 内不再重试
NameCache g_nm;

// 线程句柄要显式回收：每次 join 上一个，避免反复开面板累积内核句柄
std::thread g_nameTh;
bool        g_namesDone = false;

// 刻度光晕精灵：主题变化时烘焙一次，动态层每帧只做 DrawImage（避免每点重建 PathGradientBrush）
Bitmap* g_glowBmp  = nullptr;
bool    g_glowDark = false;

// 底图缓存：仅主题切换时重载（DPI 缩放交给 GDI+ 高质量插值）
Bitmap* g_dialBmp = nullptr;
bool    g_dialBmpDark = false;
// 中心 3D 旋钮贴图缓存：仅主题切换时重载
Bitmap* g_knobBmp = nullptr;
bool    g_knobBmpDark = false;
// ---------------------------------------------------------------- OSD

wchar_t g_osdMode[12] = L"";   // 非空：OSD 显示主题模式而非亮度百分比
int g_setHover = -1;

SetLay g_setLay;

// ---- 托盘滚轮：Win11 不再把滚轮投递给 NOTIFYICON 回调（实测 26300），
// 用低级鼠标钩子接管「托盘区」滚轮直接调亮度；点击行为不受影响（只拦滚轮）。

HHOOK g_mouseLL = nullptr;
// ---------------------------------------------------------------- 主消息窗口

// 全局前台变化：点击面板/设置窗口以外任何地方都收起（不依赖本窗口能否收到 WM_ACTIVATE）
HWINEVENTHOOK g_winHook = nullptr;
