// lumen — 原生 Windows 亮度控制
// Win32 + GDI+，无第三方运行时。启动只挂托盘；面板按需创建，关闭即销毁。
// 亮度走 DDC/CI（dxva2.dll），每次取句柄用完立即 DestroyPhysicalMonitors。

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <highlevelmonitorconfigurationapi.h>
#include <lowlevelmonitorconfigurationapi.h>
#include <physicalmonitorenumerationapi.h>
#include <wbemidl.h>
#include <winhttp.h>
#include <ws2tcpip.h>

#include <vector>
#include <map>
#include <string>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <atomic>
#include <algorithm>
#include <map>

using namespace Gdiplus;

static const double PI = 3.14159265358979323846;
#define IDR_DIAL_LIGHT 201
#define IDR_DIAL_DARK  202

inline constexpr const wchar_t* kMsgClass   = L"LumenMsgWnd";
inline constexpr const wchar_t* kBcastClass = L"LumenBcastWnd";   // 顶层隐藏：接收系统广播转发给 g_msg
inline constexpr const wchar_t* kPanelClass = L"LumenPanelWnd";
inline constexpr const wchar_t* kOsdClass   = L"LumenOsdWnd";
inline constexpr const wchar_t* kBadgeClass = L"LumenBadgeWnd";       // 任务栏日/夜贴片（无底框图标）
inline constexpr const wchar_t* kBadgeInfoClass = L"LumenBadgeInfoWnd"; // 悬停读数（名称 + 数值，无底框）
inline constexpr const wchar_t* kCfgKey     = L"Software\\lumen";

#define WM_TRAY   (WM_APP + 1)
#define WM_SHOW   (WM_APP + 2)
#define WM_AUTOHIDE (WM_APP + 4)
#define WM_NAMES   (WM_APP + 6)
#define WM_UPDATE  (WM_APP + 7)   // wParam = new tag string (heap, receiver frees)
#define WM_DIM     (WM_APP + 8)   // wParam = dev string (heap), lParam = 遮罩黑度 0-94
#define WM_BADGEOPEN (WM_APP + 10)  // 双击任务栏贴片：打开主面板（低级鼠标钩子投递）
#define WM_AUTOGAMMA (WM_APP + 11)  // HDR 下 DDC 被锁，已自动启用软件调光：弹托盘提示

// Timer ID（同一窗口内不重号；不同窗口可各自用同号）：原来全是裸数字，收进枚举防撞号
enum {
    TMR_OSD_AUTOHIDE = 1,   // OSD 窗口：1.4s 无操作自动隐藏
    TMR_AUTO         = 2,   // g_msg 60s 周期：按时间自动调节
    TMR_HDR_POLL     = 4,   // g_msg 3s 周期：HDR 状态轮询
    TMR_FAST         = 5,   // g_msg 16ms：贴片跟随任务栏
    TMR_SCREENOFF    = 6,   // g_msg 150ms：熄屏后输入轮询唤醒
    TMR_AUTO_RAMP    = 7,   // g_msg 200ms：自动亮度 5s 过渡
    TMR_SCROLL_ANIM  = 8,   // g_msg 16ms：子页滚动缓动
    TMR_HK_MSG       = 9,   // 面板 2.2s：热键提示红字
    TMR_PEND_HOTKEY  = 10,  // 面板 220ms：待注册热键延迟落盘
    TMR_SAVER        = 11,  // g_msg 1s：屏保退出轮询
    TMR_IDLE         = 12,  // g_msg 1s：静止自动降暗巡检（勿挂 16ms 快循环——v1.5.0 曾把小时当 16ms 计）
    TMR_WAKE_REPLAY  = 13,  // g_msg 700ms：唤醒/屏保退出后延迟重放亮度
    TMR_RESCAN       = 14,  // g_msg 3.5s：显示变化后补一次扫描（切换窗口内不读 DDC，之后拿真实状态）
};

#define APP_VERSION L"1.5.2"

#define HK_UP     9001
#define HK_DOWN   9002
#define HK_TOGGLE 9005
#define ID_EXIT   4


// ---- 共享结构体 ----

struct Mon {
    std::wstring dev;      // 写入分流用的设备名：DDC 屏为 \\.\DISPLAYn，内置屏为伪名 WMI
    std::wstring gdiDev;   // 真实 GDI 设备名；WMI 条目由 RefreshHdrFlags 反查内置面板路径
    std::wstring key;      // 稳定标识：显示器设备接口路径，跨重启不变
    std::wstring name;
    bool controllable = false;
    bool primary = false;
    bool wmi = false;
    bool hdr = false;      // Windows 高级色 HDR 激活（OSD 硬件 HDR 检测不到）
    ULONG sdrwl = 0;       // Windows SDR 内容白电平（HDR 激活时可读，随滑条变化）
    int  pct = 50;
    int  off = 0;          // 单屏偏移（-25..25，仅「全部显示器」同步时叠加）
    DWORD mn = 0, mx = 100;
};

struct Pal {
    Color bg1, bg2, ring, dotOn, dotOff, knob1, knob2, knobEdge,
          icon, text, sub, hint, pill, pillEdge, btn1, btn2, shadow,
          track, trackShade, prog, progDot,
          pillHover, menuBg, menuHover, danger, osdBg, osdText, osdSub, border,
          raisedHi, raisedSh, disc, discSh, iconHi;   // 拟物：左上高光 / 右下落影 / 凹盘 / 浮雕高光
};

// —— 新拟物（Soft-UI）专用色板：与 g_pal 完全隔离，设置页 / OSD / 任务栏贴片不受影响 ——
// 光源统一 135°（左上入射、右下投影）。
struct NeuPal {
    Color bgCanvas, bgBase, highlight, shadow,
          trackWell, dotOff, dotOn, dotGlow,
          textPrimary, textMuted;
};

// ---- Gamma 备份：进入软件调光前的原始 LUT（含校色曲线），退出时原样写回 ----
struct RampBak { std::wstring dev; WORD r[3][256]; };

// ---- 深度调光遮罩：gamma 下限（50%）以下的补充层 ----
// 黑色点击穿透置顶窗盖住整块屏（面板/OSD 会插回其上方）。
// 窗口生命周期只在主线程；写入线程经 WM_DIM 通知。

struct DimWnd { std::wstring dev; HWND wnd; };
// ---------------------------------------------------------------- 显示器名称（EDID）

struct NameCache {
    std::mutex m;
    std::map<std::wstring, std::wstring> names;
    std::atomic<bool> busy{false};
};

struct SetLay {
    float hdrY[5];    // 各组标题 Y（组 1..4 的分隔线画在 hdrY-12）
    float bodyY[5];   // 展开时 body 首行 Y
    float ghY;        // GitHub 卡片 Y（位于「关于」分组 body 内，跟随其折叠状态）
    float total;      // 页面总高
};

// ---- 全局状态（定义在 globals.cpp）----
extern HINSTANCE g_inst;
extern HWND g_msg;
extern HWND g_hwnd;
extern HWND g_osd;
extern POINT g_osdPos;
extern bool g_osdDrag;
extern POINT g_osdAnchor;
extern bool g_tray;
extern NOTIFYICONDATAW g_nid;
extern int g_dpi;
extern DWORD g_panelBorn;
extern bool g_dragging;
extern bool g_menuOpen;
extern int g_menuHover;
extern HANDLE g_icon;
extern std::vector<Mon> g_mons;
extern int g_sel;
extern std::wstring g_cfgSel;
extern int g_val;
extern bool g_dark;
extern std::atomic<bool> g_fail;
extern std::atomic<bool> g_failDdc;   // 失败来自 DDC 通路（区分内置屏 WMI 失败）
extern bool g_gammaEngaged;           // 自动模式已被 HDR 下 DDC 锁定触发（运行时状态，不落盘）

// HDR 下「真 SDR 调光」：用未公开的 DisplayConfigSetDeviceInfo(SET_SDR_WHITE_LEVEL=0xFFFFFFEE)
// 直接改显示器 SDR 白电平（Twinkle Tray 同路径，无需管理员、不写注册表）。
// 以接管时的白电平为 100% 锚点按比例调低；HDR 关闭/退出时还原锚点。
struct SdrTarget { LUID adapter; UINT32 id; int anchorNits; };
extern std::map<std::wstring, SdrTarget> g_sdrTargets;
extern std::atomic<bool> g_sdrUsed;      // 最近一次写入是否走了 SDR 白电平通路（诊断用）
extern std::atomic<bool> g_sdrOverlay;   // SDR 白电平已触底（80 尼特），剩余调光量由遮罩接管
int  GetSdrWhiteNits(const std::wstring& dev);
bool SetSdrWhiteNits(const std::wstring& dev, int nits);
bool SdrWhiteDim(const std::wstring& dev, int pct);
void CaptureSdrAnchors();
void RestoreSdrWhiteAll();
bool SyncSdrAnchors();   // 用户直接拖 Windows「SDR 内容亮度」滑条 → 采纳为新锚点
extern int g_cfgAuto, g_cfgDelay, g_cfgTheme, g_cfgStart;
extern int g_idleDim;             // 静止自动降暗开关（注册表 IdleDim，默认开）
extern int g_idleDimMin;          // 触发降暗的无操作分钟数（1–60，默认 2）
extern int g_idleDimPct;          // 降暗幅度：降到基准的百分比（10–90，默认 40）
extern bool g_idleDimmed;         // 当前处于静止降暗态
extern int g_dimBase;             // 降暗前基准亮度（恢复目标）
extern int g_dimTarget;           // 降暗目标亮度
extern bool g_autoRamp;
extern bool g_autoEngaged;
extern bool g_rampPost;
extern int g_rampTicks;
extern int g_autoFrom, g_autoTo, g_autoTick;
extern int g_cfgStartH, g_cfgEndH;
extern int g_dayPct, g_nightPct;
extern int g_page;
extern int g_subScroll;
extern bool g_wantSettings;
extern int g_setFold;
extern int g_setHeaderHover;
extern bool g_ghHover;
extern UINT g_hkUpMod, g_hkUpVk;
extern UINT g_hkDownMod, g_hkDownVk;
extern UINT g_hkShowMod, g_hkShowVk;
extern int g_capSlot, g_hkMsg;
extern int g_hover;
extern int g_pressIdx;
extern bool g_screenOff;
extern DWORD g_offAt;
extern DWORD g_offInputBase;
extern bool g_moved;
extern POINT g_movedPos;
extern Bitmap* g_chromeBmp;
extern int g_chromeW, g_chromeH, g_chromePage;
extern Bitmap* g_cntBmp;
extern int g_cntW, g_cntH, g_cntPage;
extern bool g_pageCacheDirty;
extern Bitmap* g_baseBmp;
extern int g_baseW, g_baseH;
extern float g_baseK;
extern bool g_baseDark;
extern bool g_baseDirty;
extern Bitmap* g_presBmp;
extern HDC g_presDC;
extern HBITMAP g_presDIB;
extern int g_presW, g_presH;
extern bool g_scrollAnim;
extern int g_scrollTo;
extern bool g_scrollDrag;
extern std::vector<std::wstring> g_offDevs;
extern std::vector<int> g_offSaved;
extern bool g_offAll;
extern std::atomic<bool> g_restoring;
extern Pal g_pal;
extern NeuPal g_neu;
extern int g_fontPct;
extern float g_fontScale;
extern int g_lang;
extern int g_langPref;
extern int g_step;
extern int g_wheelTray, g_wheelPanel;
extern int g_keyBright;
extern int g_ddcOff;
extern unsigned long long g_lastKeyTick;
extern int g_gammaDim;                // 软件调光：0 关 / 1 始终开启 / 2 HDR 下自动
// 软件调光当前是否生效：始终开启，或自动模式下已被触发
inline bool GammaActive(){ return g_gammaDim == 1 || (g_gammaDim == 2 && g_gammaEngaged); }
extern DWORD g_dispChangeTick;
extern DWORD g_saverTick;
extern DWORD g_saverInputBase;
extern std::atomic<bool> g_gammaDead;
extern std::atomic<bool> g_hdrAny;
extern std::atomic<ULONG> g_hdrAnyWl;
extern int g_cfgBadge;
extern HWND g_badge;
extern HWND g_badgeInfo;
extern int g_badgeDpi;
extern bool g_badgeShown;
extern bool g_badgeHovered;
extern bool g_badgeInfoShown;
extern int g_badgeDrawnPhase;
extern bool g_badgeDrawnDark;
extern std::wstring g_badgeInfoKey;
extern RECT g_badgeRect;
extern RECT g_badgeTaskbarRect;
extern int g_badgeEdge;
extern DWORD g_badgeSlowTick;
extern DWORD g_badgeHoverSince;
extern DWORD g_badgeLastClick;
extern POINT g_badgeLastClickPt;
extern unsigned g_hkFail;
extern HHOOK g_kbHook;
extern bool g_hookDead;
extern UINT g_hookMod;
extern int g_pendSlot;
extern UINT g_pendMod, g_pendVk;
extern std::vector<RampBak> g_rampBak;
extern std::map<std::wstring, HDC> g_dcCache;
extern std::vector<DimWnd> g_dims;
extern std::atomic<long long> g_verifyDeadUntil;
extern NameCache g_nm;
extern std::thread g_nameTh;
extern bool g_namesDone;
extern Bitmap* g_glowBmp;
extern bool g_glowDark;
extern Bitmap* g_dialBmp;
extern bool g_dialBmpDark;
extern wchar_t g_osdMode[12];
extern int g_setHover;
extern SetLay g_setLay;
extern HHOOK g_mouseLL;
extern HWINEVENTHOOK g_winHook;

// ---- 类型与常量（脚本从原 lumen.cpp 机械生成）----
// ---------------------------------------------------------------- 布局（96 DPI 逻辑坐标）

static const int   PANEL_W = 400;
static const int   PANEL_H = 570;
static const float KNOB_CX = 200.f;
static const float KNOB_CY = 215.f;   // 底图上移：给底部数值/胶囊留出呼吸
// dialRect 整体等比缩放：底图与所有沿它定位的动态元素共用此系数。
// 0.92 = v1.5.0 的 0.955 再按当前收紧后的纵向比例（PCT_Y=364）微缩，保证底座下缘留白
static const float DIAL_SCALE      = 0.92f;
static const float KNOB_R  = 110.f;
static const float DOT_R   = 174.f;
static const float TRACK_R = 106.f * DIAL_SCALE;   // 底图凹槽平底中线，随 dialRect 缩放
static const float PCT_Y   = 364.f;   // 数值位置沿用当前校准（收紧弧轨→数值→胶囊的纵向节奏）
static const float PILL_Y  = 418.f;
static const float PILL_W  = 196.f;
static const float PILL_H  = 38.f;
static const float HINT_Y  = 460.f;
static const float BTN_CY  = 524.f;
static const float BTN_R   = 24.f;    // 四按钮整行左右缘 = 200±(1.5*52+24) = 200±102，比胶囊微宽保持居中
static const float BTN_DX  = 52.f;
// 主旋钮几何（静态层与动态层共用；数值与 v1.5.0 完全一致，命中测试不受影响）
// 新拟物旋钮几何：刻度环半径刻意落在 TrackHit 的 146±20 命中带内，
// 拖拽映射与 v1.5.0 完全一致（TrackHit / DragTo 未改动）。
// 预烘焙底图：画布 358 逻辑px（含外投影），其中可见底座约 332
static const float DIAL_CANVAS     = 358.f * DIAL_SCALE;
static const float NEU_HOUSING_R   = 146.f * DIAL_SCALE;  // 手绘兜底底座半边长
static const float NEU_HOUSING_RAD = 69.f * DIAL_SCALE;
static const float WELL_OUTER      = 140.f * DIAL_SCALE;
static const float WELL_INNER      = 112.f * DIAL_SCALE;
static const float DIAL_DOT_R      = 106.f * DIAL_SCALE;  // 刻度点环：稳落凹槽平底中心
static const float DOT_BASE_R      = 3.6f * DIAL_SCALE;
static const int   DIAL_N          = 30;     // 刻度点数（28~30，避免过密）
static const float KNOB_SKIRT_R    = 100.f * DIAL_SCALE;
static const float KNOB_CAP_R      = 88.f * DIAL_SCALE;
static const float NOTCH_R         = 74.f * DIAL_SCALE;
static const int AUTO_RAMP_TICKS = 25;
static const UINT AUTO_RAMP_TIMER_MS = 200;

// 面板整体缩到 86%，逻辑坐标仍按 400x570 绘制
static const float UI_SCALE = 0.86f;
static const int BADGE_WL = 36;           // 96 DPI 逻辑尺寸（悬停选中框 + 图标）
static const int BADGE_HL = 30;

// ---- 字符串表：单表三列（key / 中文 / English），枚举与双语数组同源生成，加词条永不错位 ----
#define LUMEN_STRINGS(X) \
    X(S_BRIGHTNESS, L"亮度", L"Brightness") \
    X(S_THEME, L"主题", L"Theme") \
    X(S_AUTO, L"自动", L"Auto") \
    X(S_LIGHT, L"浅色", L"Light") \
    X(S_DARK, L"深色", L"Dark") \
    X(S_ALLMON, L"全部显示器", L"All monitors") \
    X(S_NOCTRL, L"未检测到可控显示器", L"No controllable monitor") \
    X(S_ALLMONFMT, L"全部显示器 (%d 台)", L"All monitors (%d)") \
    X(S_BUILTIN, L" (内置)", L" (built-in)") \
    X(S_PRIMARY, L" (主显示器)", L" (primary)") \
    X(S_EXTERNAL, L" (副屏)", L" (secondary)") \
    X(S_NOADJ, L" · 不可调", L" · fixed") \
    X(S_BUILTINSCR, L"内置显示屏", L"Builtin display") \
    X(S_GENERICFMT, L"通用外接显示器 %d", L"Generic monitor %d") \
    X(S_HINT, L"点击切换显示器", L"Click to switch monitor") \
    X(S_FAIL, L"写入失败：检查 DDC/CI", L"Write failed: check DDC/CI") \
    X(S_FAILHDR, L"HDR 下 DDC 亮度被固件锁定 · 可在「设置 → 亮度与显示」开启软件调光", L"DDC locked under HDR · enable Software dimming in Settings") \
    X(S_AUTOGAMMA, L"HDR 下 DDC 亮度被固件锁定，已自动启用「软件调光」，可在设置中关闭", L"DDC locked under HDR - Software dimming enabled automatically (change in Settings)") \
    X(S_BACK, L"←  返回", L"←  Back") \
    X(S_SETTINGS, L"设置", L"Settings") \
    X(S_AUTOSTART, L"开机自启", L"Start with Windows") \
    X(S_AUTOBR, L"按时间自动调节", L"Time-based auto") \
    X(S_STARTH, L"开始时间", L"Start") \
    X(S_ENDH, L"结束时间", L"End") \
    X(S_DDC, L"DDC 间隔", L"DDC delay") \
    X(S_STEP, L"步长", L"Step") \
    X(S_HOTKEYS, L"全局快捷键", L"Global hotkeys") \
    X(S_UP, L"上调", L"Up") \
    X(S_DOWN, L"下调", L"Down") \
    X(S_SHOWPILL, L"呼出面板", L"Show") \
    X(S_PRESSKEY, L"按下 Ctrl 或 Alt + 键…", L"Press Ctrl or Alt + key…") \
    X(S_OCCUPIED, L"该组合已被其他程序占用，保留原快捷键", L"Combo occupied by another app, keeping the old one") \
    X(S_NEEDMOD, L"需包含 Ctrl 或 Alt，例如 Ctrl+Alt+↑", L"Needs Ctrl or Alt, e.g. Ctrl+Alt+Up") \
    X(S_MODIFY, L"修改", L"Edit") \
    X(S_CANCEL, L"取消", L"Cancel") \
    X(S_SIG, L"lumen · DDC/CI + WMI 混合控制", L"lumen · DDC/CI + WMI hybrid control") \
    X(S_SHOWPANEL, L"显示面板", L"Show panel") \
    X(S_BRIGHTUP, L"亮度 +10", L"Brightness +10") \
    X(S_BRIGHTDN, L"亮度 -10", L"Brightness -10") \
    X(S_EXIT, L"退出 lumen", L"Exit lumen") \
    X(S_LANG, L"语言", L"Language") \
    X(S_GAMMA, L"软件调光", L"Software dimming") \
    X(S_GM_OFF, L"关", L"Off") \
    X(S_GM_AUTO, L"HDR 下自动", L"Auto under HDR") \
    X(S_GM_ALWAYS, L"始终开启", L"Always on") \
    X(S_OCCUPFMT, L"%ls %ls：组合被占用", L"%ls %ls: combo occupied") \
    X(S_UPDATEFMT, L"lumen 有新版本 %ls\nhttps://github.com/iosvcnm/lumen/releases/latest", L"lumen %ls is available\nhttps://github.com/iosvcnm/lumen/releases/latest") \
    X(S_HDR, L" · HDR", L" · HDR") \
    X(S_DAYBR, L"日间亮度", L"Day") \
    X(S_NIGHTBR, L"夜间亮度", L"Night") \
    X(S_MOUSESET, L"鼠标与键盘", L"Mouse & keyboard") \
    X(S_WHEELTRAY, L"托盘图标上滚轮调节亮度", L"Wheel on tray icon adjusts brightness") \
    X(S_WHEELPANEL, L"面板打开时滚轮调节亮度", L"Wheel in panel adjusts brightness") \
    X(S_KEYBRIGHT, L"键盘亮度键（亮度 +/−）", L"Keyboard brightness keys") \
    X(S_RESTOFF, L"屏幕已关闭", L"Screen is off") \
    X(S_RESTON, L"屏幕已恢复", L"Screen restored") \
    X(S_OFFPG, L"单屏偏移", L"Per-screen offset") \
    X(S_OFFHINT, L"只影响「全部显示器」同步；单屏直接调节不偏移", L"Sync offset applies to All-monitors only") \
    X(S_OFFRESET, L"全部归零", L"Reset all") \
    X(S_GENERAL, L"通用", L"General") \
    X(S_ABOUT, L"关于", L"About") \
    X(S_HOOKFAIL, L"键盘钩子安装失败：点击面板后仍可录入", L"Keyboard hook failed: click the panel first to record") \
    X(S_FOLL, L"跟随系统", L"Follow system") \
    X(S_FONTS, L"字体大小", L"Font size") \
    X(S_DDCKILL, L"精确熄屏（DDC 0xD6）", L"Precise screen off (DDC 0xD6)") \
    X(S_KILLWARN, L"该显示器为 KTC/MStar 方案，存在「熄屏后 OSD 永久失效」的已知固件缺陷（详见项目 README）。\n\n仍要使用 DDC 熄屏吗？选「否」将改用系统休眠，无此风险。", L"This monitor (KTC/MStar scaler) has a known firmware defect: screen-off via DDC can permanently break the OSD (see the project README).\n\nStill use DDC screen-off? Choose No to use the system display sleep instead (no risk).") \
    X(S_BADGE, L"任务栏数值贴片", L"Taskbar readout") \
    X(S_GHTITLE, L"支持 lumen", L"Support lumen") \
    X(S_GHDESC, L"为项目加星，让更多人发现", L"Star the project to help it grow") \
    X(S_GHSTAR, L"在 GitHub 加星", L"Star on GitHub") \
    X(S_DISPLAYADV, L"亮度与显示", L"Display & Brightness") \
    X(S_UNBOUND, L"未绑定", L"Unbound") \
    X(S_BINDHINT, L"按 Esc 解除绑定", L"Press Esc to unbind") \
    X(S_IDLEDIM, L"静止自动降暗", L"Idle auto-dim") \
    X(S_IDLEDIMT, L"降暗时间", L"Dim after") \
    X(S_IDLEDIMP, L"降暗幅度", L"Dim to")

enum {
#define LUMEN_STR_ID(id, cn, en) id,
    LUMEN_STRINGS(LUMEN_STR_ID)
#undef LUMEN_STR_ID
    S_COUNT
};

static const wchar_t* const STR_CN[S_COUNT] = {
#define LUMEN_STR_CN(id, cn, en) cn,
    LUMEN_STRINGS(LUMEN_STR_CN)
#undef LUMEN_STR_CN
};

static const wchar_t* const STR_EN[S_COUNT] = {
#define LUMEN_STR_EN(id, cn, en) en,
    LUMEN_STRINGS(LUMEN_STR_EN)
#undef LUMEN_STR_EN
};
// ---------------------------------------------------------------- HDR 状态（Windows 高级色）

#ifndef DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO_2
#define DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO_2 15
#endif

// 关闭选中屏幕：
// - 默认走系统广播 SC_MONITORPOWER=2（Windows 待机同款 DPMS 通路，对显示器无风险）
// - 设置页开启「精确熄屏（DDC 0xD6）」后才对 DDC 屏发 VCP 0xD6=5（可只关单屏；
//   MStar 方案显示器存在 0xD6 永久写坏 OSD 的已知固件缺陷，命中厂商黑名单时先弹系统确认框）
// 记录熄屏前亮度快照，待用户任意输入后恢复
static const wchar_t* const kOsdUnsafeVendors[] = { L"SKG" };   // KTC（issue #6），持续收集于 issue
// ---------------------------------------------------------------- 设置窗口

static const int SET_W = 360;
static const int SET_H = 420;

// ---- 设置页几何：折叠分组布局，绘制与命中判定共用同一份计算，避免两处漂移
static const float SET_L = 36.f, SET_R = 374.f;   // 右缘贴近滚动条（391），不再留大空档
static const float SET_HH    = 34.f;   // 分组标题行高
static const float SET_ROW   = 52.f;   // 通用 / 鼠标与键盘 / 关于 行高
static const float SET_HKROW = 44.f;   // 快捷键行高
static const float GH_CARD_H = 104.f;  // 底部 GitHub 卡片高度（含标题/说明/pill 按钮）
static const float GH_BTN_W  = 190.f;  // pill 按钮宽度
static const float GH_BTN_H  = 34.f;   // pill 按钮高度

// ---- 显示器下拉：面板内自绘，沿用同一套调色板与圆角
static const float MENU_W = 328.f;
static const float MENU_ITEM_H = 36.f;
static const float MENU_PAD = 12.f;

#define MENU_HIT_CALIB 900   // 菜单页脚「单屏偏移…」行

// ---- 内联小函数 ----
inline int PageH() {
    return PANEL_H;   // 所有页固定与主面板同高；内容超出时页内滚动（g_subScroll）
}
inline void InvalidateBaseCache() { g_baseDirty = true; }
inline void TouchPageCache() { g_pageCacheDirty = true; }

inline int Scale(int v) { return MulDiv(v, g_dpi, 96); }
inline float FS(float px) { return px * g_fontScale; }

// ---- 函数原型 ----
void AutoRampStop();
const wchar_t* tr(int id);
void ApplyLang();
int RegGet(const wchar_t* name, int def);
void RegPut(const wchar_t* name, int val);
std::wstring RegGetStr(const wchar_t* name, const wchar_t* def);
void RegPutStr(const wchar_t* name, const std::wstring& val);
void LoadConfig();
std::wstring KeyName(UINT vk);
std::wstring ModName(UINT m);
std::wstring HotkeyText(UINT mod, UINT vk);
void UnbindHotkey(int slot);
void ApplyHotkey(int slot, UINT mod, UINT vk);
void RegisterHotkeys();
void NotifyHotkeyFailures();
void IdleDimReset();
void IdleDimTick();
int  dimPctOf(int base);
void QueueHotkey(int slot, UINT mod, UINT vk);
bool HotkeyValid(UINT mod, UINT vk);
void StopCapture();
LRESULT CALLBACK LowLevelKey(int code, WPARAM wp, LPARAM lp);
void StartCapture(int slot);
void ApplyAutostart(bool on);
Pal DarkPal();
Pal LightPal();
NeuPal DarkNeu();
NeuPal LightNeu();
void LoadTheme();
BOOL CALLBACK MonEnum(HMONITOR h, HDC, LPRECT, LPARAM lp);
std::wstring MonitorKey(const wchar_t* dev);
std::vector<Mon> Scan();
bool WriteWmiCim(int pct);
HDC DcForDev(const std::wstring& dev);
RampBak* FindRampBak(const std::wstring& dev);
void BackupRamp(const std::wstring& dev, HDC dc);
HDC DcCached(const std::wstring& dev);
void DropDcCache();
bool WriteRamp(HDC dc, const std::wstring& dev, float scale);
void RestoreRampsAll();
void ComputeDim(int pct, float* scaleOut, int* dimOut);
bool ApplyGammaScale(const std::wstring& dev, float scale);
void ResetGammaAll();
void OverlayRegisterClass();
HWND OverlayFind(const std::wstring& dev);
void OverlayClose(const std::wstring& dev);
void OverlayCloseAll();
RECT OverlayMonitorRect(const std::wstring& dev);
void OverlayApply(const std::wstring& dev, int blackPct);
void OverlayPrune();
bool WriteOne(const std::wstring& dev, int pct, unsigned delayMs);
bool SetMonitorPowerDDC(const std::wstring& dev, DWORD mode);
int GetMonitorPowerDDC(const std::wstring& dev);
bool PowerOffDDC(const std::wstring& dev);
bool MonUnsafeOsd(const Mon& m);
void TurnOffSelectedScreen();
bool RefreshHdrFlags(std::vector<Mon>& mons);
void ApplyNames(std::vector<Mon>& mons);
void RefreshNamesAsync();
void RestoreFromScreenOff();
void Post(int pct);
void Adjust(int delta);
void RestoreBrightness(bool force = false);
void CopyDiagnostics();
void RoundRect(GraphicsPath& p, RectF r, float rad);
void DrawSun(Graphics& g, float cx, float cy, float r, Color c);
void DrawCleanSun(Graphics& g, float cx, float cy, float r, Color c);
void DrawMoon(Graphics& g, float cx, float cy, float r, Color c);
void DrawDayNight(Graphics& g, float cx, float cy, float r, Color c);
void DrawAuto(Graphics& g, float cx, float cy, float r, Color c);
void DrawGear(Graphics& g, float cx, float cy, float r, Color c);
void DrawPower(Graphics& g, float cx, float cy, float r, Color c);
void DrawTracked(Graphics& g, const wchar_t* s, Font& f, Brush& b, float cx, float y, float track);
void CardInsetShadow(Graphics& g, int W, int H);
void AddSquirclePath(GraphicsPath& p, RectF r, float radius);
void DrawNeumorphicShadow(Graphics& g, RectF base, float radius, float dx, float dy, float spread, Color color, int steps = 10, float core = 0.35f);
void DrawInnerShadowClip(Graphics& g, GraphicsPath& path, float dx, float dy, float width, Color color, int steps = 6);
Color MixC(Color a, Color b, float t);
void EnsureGlowSprite();
void DrawSquircleHousing(Graphics& g, RectF r, float radius);
void DrawRecessedTrackWell(Graphics& g);
Bitmap* LoadPngFromResource(HINSTANCE hInst, int resId);
void DrawDialBase(Graphics& g);
void DrawDialHoles(Graphics& g);
void DrawPhysicalKnob(Graphics& g);
void DrawEngravedCenterIcon(Graphics& g);
void DrawNeuConvex(Graphics& g, RectF r, float radius, Color fillA, Color fillB, float dx, float dy, float spread, bool pressed);
void DrawNeuCircle(Graphics& g, float cx, float cy, float r, bool hot, bool pressed);
void DrawPanelStatic(Graphics& g, int W, int H);
void DrawPanelDynamic(Graphics& g, int W, int H);
void BindRound(HWND h, int w, int hgt, int rad, float k = 1.0f);
RECT WorkAreaFor(HWND);
RECT SafeWorkArea(HWND h);
void ForceForeground(HWND h);
void PlacePanel();
void OnPanelPaint(HWND hwnd);
void PresentPanel(HWND hwnd);
void OnOsdPaint(HWND hwnd);
void ShowOsdNow();
void ShowOsd();
void ShowOsdMode(const wchar_t* m);
void ToggleTrack(Graphics& g, float x, float y, bool on, bool dark);
void MiniButton(Graphics& g, float x, float y, bool plus);
void RefreshSetLayout();
int SettingsPageH();
RectF SetHeaderRect(int i);
float SetRowY(int i);
float SetHkY(int i);
float SetMouseRowY(int i);
float SetAdvRowY(int i);
RectF SetToggleRect(int i);
RectF SetAdvToggleRect(int i);
RectF SetGammaValueRect();   // 软件调光三态值胶囊：唯一的点击命中区
RectF SetTimeValueRect(int i);
RectF SetTimeMinusRect(int i);
RectF SetTimePlusRect(int i);
RectF SetPctValueRect(int i);
RectF SetPctMinusRect(int i);
RectF SetPctPlusRect(int i);
RectF SetDdcValue();
RectF SetDdcMinus();
RectF SetDdcPlus();
RectF SetStepValue();
RectF SetStepMinus();
RectF SetStepPlus();
RectF SetIdleMinValue();
RectF SetIdleMinMinus();
RectF SetIdleMinPlus();
RectF SetIdlePctValue();
RectF SetIdlePctMinus();
RectF SetIdlePctPlus();
RectF SetEditRect(int i);
RectF SetKeyRect(int i);
RectF SetBackRect();
RectF SetMouseToggleRect(int i);
RectF SetLangRect();
RectF SetLangValueRect();
RectF SetFontValueRect();
RectF SetFontMinusRect();
RectF SetFontPlusRect();
RectF GithubCardRect();
RectF GithubBtnRect();
int SubScrollMax();
void ScrollTo(int ny);
void ScrollAnimTick();
void ScrollbarGeom(int contentEnd, float& trackY0, float& viewH, float& thumbH, int& maxS);
int ScrollFromDragY(int y, int contentEnd);
void DrawScrollbar(Graphics& g, int W, int H, int contentEnd);
bool InRect(const RectF& r, int x, int y);
void DrawChevron(Graphics& g, float cx, float cy, bool open, Color c);
void DrawGitHubMark(Graphics& g, float cx, float cy, float r, Color c);
void DrawGithubCard(Graphics& g);
void DrawSubPageCard(Graphics& g, int W, int H);
void DrawSettingsChrome(Graphics& g, int W, int H);
void DrawSettingsContent(Graphics& g, int W, int H);
void DrawSettingsStatus(Graphics& g, int W, int H);
float CalRowY(int i);
RectF CalMinusRect(int i);
RectF CalPlusRect(int i);
RectF CalResetRect();
void DrawCalibChrome(Graphics& g, int W, int H);
void DrawCalibContent(Graphics& g, int W, int H);
void HidePanel();
int TrackHit(int x, int y);
void DragTo(int x, int y);
int MenuCount();
RectF MenuBox(int H);
RectF MenuItemRect(int i, int H);
int MenuHit(int x, int y, int H);
void ApplyMonitorSel(int idx);
void MatchSavedSelection();
void DrawMonitorMenu(Graphics& g, int W, int H);
int HitButton(int x, int y);
void OnQuickAction(int idx);
LRESULT OnPanelMouseMove(HWND hwnd, LPARAM lp);
void OnPanelMouseLeave(HWND hwnd);
bool SetGeneralClick(HWND hwnd, int x, int sy);
bool SetMouseClick(HWND hwnd, int x, int sy);
bool SetAdvClick(HWND hwnd, int x, int sy);
bool SetHotkeyClick(HWND hwnd, int x, int sy);
void OnSettingsPageClick(HWND hwnd, int x, int y);
LRESULT OnPanelLButtonDown(HWND hwnd, LPARAM lp);
LRESULT OnPanelWheel(HWND hwnd, WPARAM wp);
LRESULT OnPanelKeyDown(HWND hwnd, WPARAM wp);
void OnPanelTimer(HWND hwnd, WPARAM wp);
void OnPanelDragEnd(HWND hwnd);
LRESULT OnPanelDpiChanged(HWND hwnd, WPARAM wp, LPARAM lp);
void OnPanelDisplayChange();
LRESULT CALLBACK PanelProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
HICON MakeIcon(int size);
void AddTray();
bool IconRect(RECT* rc);
void RemoveTray();
void ShowPanel();
void TogglePanel();
void DoGammaToggle();
void ShowMenu();
bool TaskbarIsDark();
std::wstring BadgeMonitorName();
int BadgeValue();
Color BadgeAccent();
Color BadgeTextColor();
void BadgePresent(HWND hwnd);
void BadgeInfoLayout(int* wl, int* hl);
void BadgeInfoHide();
void BadgeInfoRefresh();
bool BadgeInfoCreate();
void BadgeInfoShow();
void BadgeInfoPresent(HWND hwnd);
LRESULT CALLBACK BadgeInfoProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
LRESULT CALLBACK BadgeProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
bool BadgeAbove(HWND a, HWND b);
void BadgeInvalidate();
void BadgeDestroy();
bool TaskbarRect(RECT* trOut, int* dpiOut, float* visFrac, RECT* monOut);
bool BadgeCreate();
void BadgeHideNow();
void BadgeMaintain();
bool BadgeHitTest(POINT pt);
void BadgeApplyEnabled();
bool HostIsPublic(const wchar_t* host);
bool TagNewer(const wchar_t* tag);
DWORD WINAPI CheckUpdateTh(LPVOID);
LRESULT CALLBACK MouseLL(int code, WPARAM wp, LPARAM lp);
void CALLBACK WinEventProc(HWINEVENTHOOK, DWORD ev, HWND hwnd, LONG, LONG, DWORD, DWORD);
void RampPost(int pct);
void AutoRampTick();
void StartAutoRamp(int from, int to, int ticks);
void ApplyAutoBrightness();
LRESULT OnMsgRawInput(HWND hwnd, LPARAM lp);
void OnMsgWlCal(WPARAM wp);
void OnMsgTimer(HWND hwnd, WPARAM wp);
void OnMsgUpdate(WPARAM wp);
void OnMsgDisplayChange(HWND hwnd, UINT msg, WPARAM wp);
void OnMsgClose();
LRESULT CALLBACK MsgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
void RegisterClasses();
void WriterStart();
void WriterStop();
void WriterClearSick();
