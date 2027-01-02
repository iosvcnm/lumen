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
#include <ctime>
#include <atomic>
#include <algorithm>
#include <map>

using namespace Gdiplus;

static const double PI = 3.14159265358979323846;
#define IDR_DIAL_LIGHT 201
#define IDR_DIAL_DARK  202
#define IDR_KNOB_LIGHT 203
#define IDR_KNOB_DARK  204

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
#define WM_UPDATE  (WM_APP + 7)   // wParam = new tag string (heap, receiver frees), lParam = 检查序号
#define WM_DIM     (WM_APP + 8)   // wParam = dev string (heap), lParam = 遮罩黑度 0-94
#define WM_BADGEOPEN (WM_APP + 10)  // 双击任务栏贴片：打开主面板（低级鼠标钩子投递）
#define WM_AUTOGAMMA (WM_APP + 11)  // HDR 下 DDC 被锁，已自动启用软件调光：弹托盘提示
#define WM_UPDATE_OK   (WM_APP + 12)  // 更新检查完成：无新版本；lParam = 检查序号
#define WM_UPDATE_FAIL (WM_APP + 13)  // 更新检查完成：失败/超时；lParam = 检查序号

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
    TMR_UPDATE_ANIM  = 16,  // g_msg 16ms：手动检测时按钮内 spinner 旋转（结束后自动停表）
    TMR_UPDATE_AUTO  = 18,  // g_msg 8s：启动静默检测延迟（不占用 g_updateChecking）
    TMR_UPDATE_WATCH = 19,  // g_msg 12s：手动检测超时兜底
    TMR_STARTUP_SCAN = 20,  // g_msg 2.5s：开机自启后补一次显示器枚举（驱动/桌面就绪前首次扫描可能为空）
    TMR_TRAY_RETRY   = 21,  // g_msg 3s：Explorer 未就绪时托盘注册失败的重试
    TMR_RAWZONE      = 22,  // g_msg 100ms：光标是否在任务栏区域 → 鼠标 Raw Input 按需装卸
    TMR_AUTOHIDE     = 23,  // 面板：展示冷却期内收到失活，延后重发 WM_AUTOHIDE（避免把快速点外部丢弃）
};

#define APP_VERSION L"1.6.4"

// 项目 URL 单一来源（关于页按钮 / 更新跳转 / 检测端点）
inline constexpr const wchar_t* kUrlProject  = L"https://github.com/iosvcnm/lumen";
inline constexpr const wchar_t* kUrlReleases = L"https://github.com/iosvcnm/lumen/releases/latest";
inline constexpr const wchar_t* kUrlApiLatest = L"https://api.github.com/repos/iosvcnm/lumen/releases/latest";

// 字体：全程序统一字体族名。中文系统用微软雅黑 UI；其它语言环境由 FontFamilyOr() 回退 Segoe UI
inline constexpr const wchar_t* kFontCJK    = L"Microsoft YaHei UI";
inline constexpr const wchar_t* kFontLatin  = L"Segoe UI";
const wchar_t* UiFont();         // 按当前 UI 语言返回字体族（strings.cpp）；名字避开 GDI+ 的 FontFamily 类

// 极简调试日志：默认零开销；--log 启动参数开启，输出到 OutputDebugStringW（tools/dbglisten.exe 可抓）
extern bool g_logEnabled;
void LogDbgV(const wchar_t* tag, const wchar_t* fmt, va_list ap);
#ifdef _DEBUG
#define LOGDBG(tag, ...) LogDbgV(tag, __VA_ARGS__)
#else
// Release 下保留开关能力：调用点展开为条件可编译的普通函数调用（关闭时仅一次分支）
inline void LogDbgDo(const wchar_t* tag, const wchar_t* fmt, ...) {
    va_list ap; va_start(ap, fmt);
    LogDbgV(tag, fmt, ap);
    va_end(ap);
}
#define LOGDBG(tag, ...) LogDbgDo(tag, __VA_ARGS__)
#endif

// —— 检查更新状态 ——
// 结果态改为「持久显示」：不再有旋转缓出 / 自动回落，检查完成后状态行一直保留到下次检查。
// 只有 Checking 需要 16ms spinner；其余都是静态文字，画在内容缓存层即可。
enum class UpdateBtnState {
    Idle,            // 尚未检查 / 无结果：状态行提示「点击检查更新」
    Checking,        // 检测中：按钮内 spinner 旋转
    UpToDate,        // 已是最新：持久显示「✓ 已是最新版本 · 上次检查 HH:MM」
    UpdateAvailable, // 有新版本：持久显示，按钮变「前往更新」
    Failed           // 失败/超时：持久显示「检查更新失败，请重试」
};
inline constexpr DWORD UPDATE_WATCHDOG_MS = 12000;

#define HK_UP     9001
#define HK_DOWN   9002
#define HK_TOGGLE 9005
#define ID_EXIT   4


// ---- 共享结构体 ----

struct Mon {
    std::wstring dev;      // 写入分流用的设备名：DDC 屏为 \\.\DISPLAYn，内置屏为伪名 WMI
    std::wstring gdiDev;   // 真实 GDI 设备名；WMI 条目由 RefreshHdrFlags 反查内置面板路径
    std::wstring key;      // 稳定标识：显示器设备接口路径，跨重启不变
    std::wstring name;     // 原始/回退名称：EDID 友好名，或「通用外接显示器 N」/「内置显示屏」，含去重后缀
    std::wstring customName;   // 用户自定义名称（Name_<key>）；非空时优先于 name 显示，绝不覆盖 name
    bool controllable = false;
    bool hasMemory = false;    // 本次 DDC 读失败，但注册表里存在上次亮度记忆（视同可调，用记忆值当基准）
    bool primary = false;
    bool wmi = false;
    bool hdr = false;      // Windows 高级色 HDR 激活（OSD 硬件 HDR 检测不到）
    bool hdrCapable = false;   // 显示器支持高级色/HDR（RefreshHdrFlags 读 advancedColorSupported）
    ULONG sdrwl = 0;       // Windows SDR 内容白电平（HDR 激活时可读，随滑条变化）
    int  pct = 50;
    int  off = 0;          // 单屏偏移（-25..25，仅「全部显示器」同步时叠加）
    DWORD mn = 0, mx = 100;
};

// 「可调」判定：DDC 本次读成功，或虽读失败但历史有记忆值。偶发读失败不该让整块屏从列表里消失，
// 更不该让 g_val 退回 50 这个假的基准（见 issue #14）。
inline bool Adjustable(const Mon& m) { return m.controllable || m.hasMemory; }

// 统一的「最终显示名」：自定义名（非空）> 原始 EDID 名 / 通用回退名。所有展示点都走它，避免前后不一致。
inline const std::wstring& DisplayName(const Mon& m) { return m.customName.empty() ? m.name : m.customName; }

// 自定义名长度上限（UTF-16 单元）。写入/读取都裁剪到此长度，保护面板布局。
inline constexpr int kNameMax = 48;
// 去首尾空白并截断到 kNameMax；截断后若末位落在高代理区（0xD800..0xDBFF），退一格避免留下半个代理对。
inline std::wstring TrimName(const std::wstring& in) {
    size_t b = 0, e = in.size();
    auto ws = [](wchar_t c) { return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n'; };
    while (b < e && ws(in[b])) ++b;
    while (e > b && ws(in[e - 1])) --e;
    std::wstring t = in.substr(b, e - b);
    if ((int)t.size() > kNameMax) {
        t.resize(kNameMax);
        if (!t.empty() && t.back() >= 0xD800 && t.back() <= 0xDBFF) t.pop_back();
    }
    return t;
}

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
extern bool g_renaming;   // 重命名流程进行中（右键菜单 / 内联编辑框）：抑制面板自动隐藏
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
// 系统 HDR 内容亮度（SDR 白电平）设定：final=false 拖动中（不落盘），true 松手提交；
// 写入后同步该屏锚点 / 上次写入值 / 内存读数（面板「HDR 基准」与状态行即时刷新）
bool SetDisplaySdrWhiteLevel(const std::wstring& dev, int nits, bool final);
bool SdrWhiteDim(const std::wstring& dev, int pct);
bool SetAdvancedColorState(const std::wstring& dev, bool enable);   // 系统级 HDR 开关（未公开 API）
void ToggleHdr();                                                   // 主面板 HDR 按钮动作
void CaptureSdrAnchors();
void RestoreSdrWhiteAll();
bool SyncSdrAnchors();   // 用户直接拖 Windows「SDR 内容亮度」滑条 → 采纳为新锚点
extern int g_cfgAuto, g_cfgDelay, g_cfgTheme, g_cfgStart;
extern int g_idleDim;             // 静止自动降暗开关（注册表 IdleDim，默认开）
extern int g_idleDimMin;          // 触发降暗的无操作分钟数（1–60，默认 2）
extern int g_idleDimPct;          // 降暗至：当前使用亮度的百分比（10–90，默认 40）
extern bool g_idleDimmed;         // 当前处于静止降暗态
extern DWORD g_idleExitTick;      // 最近一次退出降暗的时刻（GetTickCount，0 = 从未/久远）
extern DWORD g_idleActivityTick;  // 键鼠或手柄的最后活跃时刻（GetTickCount，0 = 尚未观测）
extern DWORD g_idleResumeTick;    // 启动/唤醒后重新计算静止降暗的起点
extern int g_dimBase;             // 降暗前基准亮度（恢复目标）
extern int g_dimTarget;           // 降暗目标亮度
extern bool g_autoRamp;
extern bool g_autoEngaged;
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
extern bool g_updateHover;              // 关于组「检查更新」按钮悬停
extern std::wstring g_remoteVer;        // 检测到的远端版本（无 v 前缀），空 = 未发现更新
extern std::atomic<bool> g_updateChecking;
extern UpdateBtnState g_updateBtnState;       // 检查更新可见状态（持久，不自动回落）
extern bool g_updateCheckManual;              // 本轮检测由手动点击触发（需要可见 spinner 反馈）
extern ULONG_PTR g_updateCheckSeq;            // 检测序号：丢弃超时/旧线程迟到的结果
extern int g_updateLastCheckAt;               // 上次检查完成时刻（unix 秒，用于「上次检查 HH:MM」）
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
extern bool g_scrollDrag;         // 滚动条拖动中
extern bool g_hdrWlDrag;          // 设置页「系统 HDR 内容亮度」滑块拖动中（拖动中 final=false）
extern int  g_hdrWlDragNits;      // 拖动中的临时值（松手才提交 final=true）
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
extern bool g_hdrSwitching;          // 主面板 HDR 按钮切换中（防连点锁定，TMR_RESCAN 完成后解除）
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
extern Bitmap* g_knobBmp;
extern bool g_knobBmpDark;
extern wchar_t g_osdMode[12];
extern int g_setHover;
extern SetLay g_setLay;
extern HHOOK g_mouseLL;
extern HWINEVENTHOOK g_winHook;

// ---- 类型与常量（脚本从原 lumen.cpp 机械生成）----
// ---------------------------------------------------------------- 布局（96 DPI 逻辑坐标）

static const int   PANEL_W = 400;
static const int   PANEL_H = 570;
// —— 旧版 3D 旋钮底图（400×400 PNG，含轨道槽 + 立体旋钮）：沿用它原有的全部校准值 ——
// dialRect 整体等比缩放：底图与所有沿它定位的动态元素共用此系数
static const float DIAL_SCALE  = 0.92f;
static const float DIAL_CANVAS = 358.f * DIAL_SCALE;
static const float KNOB_CX = 0.50f * PANEL_W;    // 200
static const float KNOB_CY = 0.39f * PANEL_H;    // 222.3
// 角度（GDI+ 角：0°=右，顺时针）：钟面 210° 起 + 300° 跨度，底部 60° 开口
static const float ARC_START = 120.f;
static const float ARC_SPAN  = 300.f;
// 正圆裁剪：底图 400px 内轨道槽 105–131px、台面到 138px、Squircle 外缘暗沟从 ~141px 起。
// 裁在 136px 只留正圆台面（含轨道槽与旋钮），暗沟与其外的方形底座全部裁掉
static const float DIAL_CLIP_R = 136.f / 400.f * 358.f * DIAL_SCALE;
// 天蓝进度弧 + 外层凹陷弧槽（同圆心、同半径、同起止角）
// 槽宽固定；条宽 = 槽宽 × 52%（浅色蓝条）/ × 42%（深色金条，发光会视觉膨胀故收窄），两侧露出槽底
// 槽内缘距正圆台面外缘 4px，与圆形底图之间保持清晰界线不粘连
static const float W_GROOVE   = 0.045f * PANEL_W;                        // 18
static const float ARC_W      = W_GROOVE * 0.52f;                       // 9.4  浅色蓝条
static const float ARC_W_DARK = W_GROOVE * 0.42f;                       // 7.6  深色金条
static const float ARC_R      = DIAL_CLIP_R + 4.f + W_GROOVE * 0.5f;   // 125
// 旧版刻度环 / 旋钮几何（数值与底图校准完全一致）
static const float TRACK_R      = 106.f * DIAL_SCALE;   // 刻度点环：稳落凹槽平底中心
static const float DIAL_DOT_R   = 106.f * DIAL_SCALE;
static const float DOT_BASE_R   = 3.6f * DIAL_SCALE;
static const int   DIAL_N       = 30;
static const float KNOB_SKIRT_R = 100.f * DIAL_SCALE;
static const float KNOB_CAP_R   = 88.f * DIAL_SCALE;
static const float NOTCH_R      = 74.f * DIAL_SCALE;
static const float WELL_OUTER   = 140.f * DIAL_SCALE;   // 手绘兜底用
static const float WELL_INNER   = 112.f * DIAL_SCALE;
static const float ICON_R     = 46.f * DIAL_SCALE;      // 中心图标
static const float ICON_IR    = 28.f * DIAL_SCALE;
static const float KNOB_CANVAS = 0.64f * PANEL_W;  // 256  旋钮贴图画布（仅底图缺失时兜底）
// —— 字标 / 百分比 / 控件 / 按钮 ——
static const float LOGO_Y     = 0.06f * PANEL_H;  // 34.2 字标区顶部
static const float LOGO_CY    = 44.f;             // 字标墨迹视觉中心：上缘留白 ≈ 与凹槽顶部间距（≈33）
static const float PCT_Y      = 0.66f * PANEL_H;  // 376.2 百分比
static const float PILL_Y     = 0.745f * PANEL_H; // 424.65 下拉框
static const float PILL_W     = 0.48f * PANEL_W;  // 192  下拉框独立水平居中
static const float PILL_H     = 0.065f * PANEL_H; // 37.05
static const float HDR_W      = 0.17f * PANEL_W;  // 68
static const float HDR_GAP    = 0.03f * PANEL_W;  // 12   下拉框右缘 → HDR 按钮
static const float HINT_Y     = 0.83f * PANEL_H;  // 473.1 状态栏
static const float BTN_CY     = 0.915f * PANEL_H; // 521.55 底部按钮中心
static const float BTN_R      = 0.0675f * PANEL_W;// 27  按钮半径
static const float BTN_DX     = 0.145f * PANEL_W; // 58  按钮中心距
static const int AUTO_RAMP_TICKS = 25;
static const UINT AUTO_RAMP_TIMER_MS = 200;

enum class BrightnessWriteKind { User, Ramp, Replay };

inline bool SyncIdleDimBase(bool dimmed, BrightnessWriteKind kind){
    return dimmed && kind == BrightnessWriteKind::User;
}

inline bool PersistBrightnessWrite(bool dimmed, BrightnessWriteKind kind){
    return kind == BrightnessWriteKind::User || (kind == BrightnessWriteKind::Ramp && !dimmed);
}

inline DWORD LatestActivityTick(DWORD keyboardMouse, DWORD gamepad){
    if (!gamepad) return keyboardMouse;
    return (LONG)(gamepad - keyboardMouse) > 0 ? gamepad : keyboardMouse;
}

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
    X(S_AUTOBR, L"定时昼夜亮度", L"Day/night schedule") \
    X(S_STARTH, L"日间开始", L"From") \
    X(S_ENDH, L"夜间开始", L"Until") \
    X(S_DDC, L"DDC 间隔", L"DDC") \
    X(S_STEP, L"调节步进", L"Step") \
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
    X(S_GAMMA, L"调光方式", L"Dimming") \
    X(S_GM_OFF, L"仅硬件背光", L"Hardware only") \
    X(S_GM_AUTO, L"HDR 自动接管", L"HDR auto") \
    X(S_GM_ALWAYS, L"始终软件接管", L"Software always") \
    X(S_GM_HINT_AUTO, L"HDR 下调系统白电平，触底后遮罩补暗", L"SDR white level + overlay under HDR") \
    X(S_GM_HINT_SOFT, L"跳过 DDC/WMI 硬件背光，适合调光失灵的屏幕", L"Skip DDC/WMI for stubborn screens") \
    X(S_GM_HINT_HW, L"仅用显示器原生背光，HDR 开启时可能无法调暗", L"Backlight only; may not dim under HDR") \
    X(S_OCCUPFMT, L"%ls %ls：组合被占用", L"%ls %ls: combo occupied") \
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
    X(S_DDCKILL, L"硬件熄屏", L"Hardware screen off") \
    X(S_KILLWARN, L"该显示器为 KTC/MStar 方案，存在「熄屏后 OSD 永久失效」的已知固件缺陷（详见项目 README）。\n\n仍要使用 DDC 熄屏吗？选「否」将改用系统休眠，无此风险。", L"This monitor (KTC/MStar scaler) has a known firmware defect: screen-off via DDC can permanently break the OSD (see the project README).\n\nStill use DDC screen-off? Choose No to use the system display sleep instead (no risk).") \
    X(S_KILLWARN_SMALL, L"部分 KTC/MStar 机型可能影响 OSD 菜单，建议保持关闭", L"Some KTC/MStar models may break the OSD menu") \
    X(S_BADGE, L"任务栏数值贴片", L"Taskbar readout") \
    X(S_GHTITLE, L"支持 lumen", L"Support lumen") \
    X(S_GHDESC, L"为项目加星，让更多人发现", L"Star the project to help it grow") \
    X(S_GHSTAR, L"在 GitHub 加星", L"Star on GitHub") \
    X(S_UPDATEBTN, L"前往更新", L"Get update") \
    X(S_UPDATEHINT, L"有新版本 v%ls", L"New version v%ls") \
    X(S_UPDATENOTICE, L"lumen 有新版本 v%ls · 点击前往获取", L"lumen v%ls is available · click to open") \
    X(S_CHKUPDATE, L"检查更新", L"Check for updates") \
    X(S_CHKCHECKING, L"检查中", L"Checking") \
    X(S_CHKRETRY, L"重试", L"Retry") \
    X(S_UPTODATE, L"已是最新版本", L"You're up to date") \
    X(S_CHECKINGNOW, L"正在检查更新…", L"Checking for updates…") \
    X(S_CHECKFAIL, L"检查更新失败，请重试", L"Check failed, please retry") \
    X(S_LASTCHECK, L"上次检查 %ls", L"Last checked %ls") \
    X(S_IDLEHINT, L"点击「检查更新」获取最新版本", L"Click \"Check for updates\" for the latest") \
    X(S_UPDATEAVAIL, L"发现新版本 v%ls · 建议前往更新", L"New version v%ls available · get it now") \
    X(S_DISPLAYADV, L"亮度与显示", L"Display & Brightness") \
    X(S_UNBOUND, L"未绑定", L"Unbound") \
    X(S_BINDHINT, L"按 Esc 解除绑定", L"Press Esc to unbind") \
    X(S_IDLEDIM, L"静止自动降暗", L"Idle auto-dim") \
    X(S_IDLEDIMT, L"降暗时间", L"After") \
    X(S_IDLEDIMP, L"降暗至", L"Dim to") \
    X(S_SEC_SCHED, L"定时亮度", L"Schedule") \
    X(S_SEC_DIM, L"智能降暗", L"Auto dim") \
    X(S_SEC_HW, L"硬件与兼容", L"Hardware & compatibility") \
    X(S_HDR_ON, L"点击关闭 HDR", L"Click to disable HDR") \
    X(S_HDR_OFF, L"点击开启 HDR", L"Click to enable HDR") \
    X(S_HDR_DISABLED, L"当前显示器不支持 HDR", L"Current monitor doesn't support HDR") \
    X(S_HDR_MULTI, L"请先选择具体显示器再切换 HDR", L"Select a monitor to toggle HDR") \
    X(S_HDR_SWITCHING, L"切换中…", L"Switching…") \
    X(S_HDRWL, L"系统 HDR 内容亮度", L"HDR content brightness") \
    X(S_HDRWL_HINT, L"仅对当前 HDR 显示器生效 · 基准 = 系统 SDR 白电平", L"Current HDR monitor only · equals the SDR white level") \
    X(S_HDRWL_OFF, L"当前显示器未开启 HDR，无法调节", L"Turn on HDR for this monitor to adjust") \
    X(S_HDRBASE, L"HDR 基准", L"HDR base") \
    X(S_STAT_HDR, L"HDR 基准 %d nit · 当前 %d nit", L"HDR base %d nit · now %d nit") \
    X(S_STAT_OVERLAY, L"HDR 基准 %d nit · 遮罩补暗中", L"HDR base %d nit · overlay dimming") \
    X(S_STAT_SDR, L"SDR 背光调光 · 点击切换显示器", L"SDR backlight · click to switch monitor") \
    X(S_STAT_MIXED, L"多屏同步调光 · 含 HDR 屏", L"Multi-monitor sync · with HDR") \
    X(S_STAT_MIXED_NO, L"多屏同步调光", L"Multi-monitor sync") \
    X(S_STAT_CALIB, L"正在校准 HDR 基准…", L"Calibrating HDR base…") \
    X(S_RENAME, L"重命名…", L"Rename…") \
    X(S_RENAME_TITLE, L"重命名显示器", L"Rename monitor") \
    X(S_RESTOREDEF, L"恢复默认", L"Restore default") \
    X(S_BTN_OK, L"确定", L"OK") \
    X(S_RESTORENAME, L"恢复默认名称", L"Restore default name")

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
#ifndef DISPLAYCONFIG_DEVICE_INFO_SET_ADVANCED_COLOR_STATE
#define DISPLAYCONFIG_DEVICE_INFO_SET_ADVANCED_COLOR_STATE 12   // 未公开 API（Twinkle Tray 同路径），切换系统级 HDR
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

// ---- 设置页几何：折叠分组布局，绘制与命中判定共用同一份计算，避免两处漂移 ----
// 排版规格按「100% DPI 屏幕像素」书写，统一除以 UI_SCALE 换算到 400×570 逻辑坐标系，
// 这样屏幕上的实际尺寸与规格数值一致（面板整体 86% 缩放不再把设置页文字压小）。
static const float SET_M        = 20.f / UI_SCALE;              // 页面左右外边距
static const float SET_L        = SET_M;                        // 左侧文字对齐线
static const float SET_R        = PANEL_W - SET_M;              // 右侧控件对齐线
static const float SET_TITLE_TOP = 16.f / UI_SCALE;             // 顶部外边距
static const float SET_TITLE_H  = 40.f / UI_SCALE;              // 顶部标题栏高
static const float SET_VIEW_TOP = 68.f / UI_SCALE;              // 首个分组标题顶 = 16 + 40 + 12
static const float SET_GRP_GAP  = 18.f / UI_SCALE;              // 上一组末项底 → 下一组标题顶
static const float SET_HH       = 18.f / UI_SCALE;              // 分组标题文字行高
static const float SET_HGAP     = 8.f / UI_SCALE;               // 分组标题 → 首项
static const float SET_ROW_H    = 36.f / UI_SCALE;              // 单行设置项行高
static const float SET_ROW2_H   = 48.f / UI_SCALE;              // 带副标题说明项行高
static const float SET_ROW_GAP  = 6.f / UI_SCALE;               // 同组相邻项垂直间距
static const float SET_ROW      = SET_ROW_H + SET_ROW_GAP;      // 单行项行距
static const float SET_ROW2     = SET_ROW2_H + SET_ROW_GAP;     // 说明项行距
static const float SET_HKROW    = SET_ROW;                      // 快捷键行距
static const float SET_BOT_M    = 16.f / UI_SCALE;              // 底部外边距
static const float SET_FOOT_H   = 40.f / UI_SCALE;              // 底部状态行占位（8 间距 + 文字 + 16 底边距）
static const float GH_CARD_H = 104.f;  // 底部 GitHub 卡片高度（含标题/说明/pill 按钮）
static const float GH_BTN_W  = 190.f;  // pill 按钮宽度
static const float GH_BTN_H  = 34.f;   // pill 按钮高度
// 「关于」组 body = 版本行 + 状态行 + 间距 + GitHub 卡片；ghY 指向卡片顶
static const float ABOUT_VER_H    = 30.f;                     // 版本行（lumen vX + 检查更新按钮）
static const float ABOUT_STAT_H   = 16.f;                     // 状态行（已是最新 / 检查中 / 发现新版本）
static const float ABOUT_CARD_GAP = 10.f;                     // 状态行 → GitHub 卡片
static const float ABOUT_HEAD_H   = ABOUT_VER_H + ABOUT_STAT_H + ABOUT_CARD_GAP;

// ---- 显示器下拉：面板内自绘，沿用同一套调色板与圆角
static const float MENU_W = 328.f;
static const float MENU_ITEM_H = 36.f;
static const float MENU_PAD = 12.f;
static const float MENU_SEP_H = 9.f;        // 菜单分隔带（上下间距 + 1px 线）
static const float HDR_WL_MIN = 80.f;       // 系统 HDR 内容亮度范围（尼特）
static const float HDR_WL_MAX = 480.f;
static const int   HDR_WL_GRID = 4;         // 系统白电平的写入粒度（尼特）

#define MENU_HIT_CALIB 900   // 菜单页脚「单屏偏移…」行
#define MENU_HIT_HDR_MINUS 901
#define MENU_HIT_HDR_PLUS  902
#define MENU_HIT_HDR_BODY  903

// ---- 内联小函数 ----
inline int PageH() {
    return PANEL_H;   // 所有页固定与主面板同高；内容超出时页内滚动（g_subScroll）
}
inline void InvalidateBaseCache() { g_baseDirty = true; }
inline void TouchPageCache() { g_pageCacheDirty = true; }

inline int Scale(int v) { return MulDiv(v, g_dpi, 96); }
inline float FS(float px) { return px * g_fontScale; }
// 设置页排版单位：规格按 100% DPI 屏幕像素书写，换算到逻辑坐标；字号另乘用户字体缩放
inline float SU(float px) { return px / UI_SCALE; }
inline float SFS(float px) { return px / UI_SCALE * g_fontScale; }

// ---- 函数原型 ----
void AutoRampStop();
const wchar_t* tr(int id);
void ApplyLang();
int RegGet(const wchar_t* name, int def);
void RegPut(const wchar_t* name, int val);
std::wstring RegGetStr(const wchar_t* name, const wchar_t* def);
void RegPutStr(const wchar_t* name, const std::wstring& val);
void RegDelStr(const wchar_t* name);   // 删除一个字符串值（不存在时静默）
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
void IdleDimRestartTimer();
int  dimPctOf(int base);
bool XInputPadActive();   // 手柄（XInput）本拍是否有有意义输入：按键按下/摇杆超死区/扳机超阈值
void QueueHotkey(int slot, UINT mod, UINT vk);
bool HotkeyValid(UINT mod, UINT vk);
void StopCapture();
LRESULT CALLBACK LowLevelKey(int code, WPARAM wp, LPARAM lp);
void StartCapture(int slot);
void ApplyAutostart(bool on);
void RepairAutostart();          // 启动时修复旧版写入的未加引号/无 --autostart 的 Run 值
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
void RefreshNamesIfNeeded();      // 启动首扫 / 重扫描 / 显示变化后按需取一次名字（别只在开面板时取）
void RestoreFromScreenOff();
void Post(int pct, BrightnessWriteKind kind = BrightnessWriteKind::User);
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
void FillPanelCard(Graphics& g, int W, int H);   // 平坦哑光底色 + 1px 淡轮廓（主面板 / 设置页共用）
void AddSquirclePath(GraphicsPath& p, RectF r, float radius);
void DrawNeumorphicShadow(Graphics& g, RectF base, float radius, float dx, float dy, float spread, Color color, int steps = 10, float core = 0.35f);
void DrawInnerShadowClip(Graphics& g, GraphicsPath& path, float dx, float dy, float width, Color color, int steps = 6);
Color MixC(Color a, Color b, float t);
void EnsureGlowSprite();
void DrawSquircleHousing(Graphics& g, RectF r, float radius);
void DrawRecessedTrackWell(Graphics& g);
Bitmap* LoadPngFromResource(HINSTANCE hInst, int resId);
void DrawDialBase(Graphics& g);
void DrawKnobBase(Graphics& g);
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
int SettingsPageH();      // 设置页内容总高（末组底 + 底部外边距）
int SubContentEnd();      // 当前子页（设置 / 校准）内容总高
float PageClipTop();      // 当前子页内容可视区顶（标题栏之下；校准页另让出说明行）
RectF SetHeaderRect(int i);
float SetRowY(int i);
float SetHkY(int i);
float SetMouseRowY(int i);
float SetAdvRowY(int i);
RectF SetToggleRect(int i);
RectF SetAdvToggleRect(int i);
RectF SetGammaValueRect();   // 软件调光三态值胶囊：唯一的点击命中区
RectF SetHdrWlRowRect();     // 「系统 HDR 内容亮度」整行（起拖区）
RectF SetHdrWlTrackRect();   // 滑轨视区（含竖向 ± 抓取余量）
int   HdrWlValue();          // 当前选中屏的 HDR 基准尼特（无 HDR / 读不到时 0）
bool  HdrWlEnabled();        // 当前选中屏是否可调
void  ApplyHdrWl(int nits, bool final);
int   HdrWlNitsFromX(int x);  // 滑轨 x（逻辑坐标）→ 80–480 尼特（20 吸附）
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
RectF AboutCheckBtnRect();
void DrawAboutUpdateRow(Graphics& g);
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
int  CalibContentEnd();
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
void SyncValToSelection();        // g_val 跟着选择走：单屏取该屏百分比，全部显示器取平均值
void DrawMonitorMenu(Graphics& g, int W, int H);
int HitButton(int x, int y);
RectF HdrBtnRect();
void OnQuickAction(int idx);
LRESULT OnPanelMouseMove(HWND hwnd, LPARAM lp);
void OnPanelMouseLeave(HWND hwnd);
bool SetGeneralClick(HWND hwnd, int x, int sy);
bool SetMouseClick(HWND hwnd, int x, int sy);
bool SetAdvClick(HWND hwnd, int x, int sy);
bool SetHotkeyClick(HWND hwnd, int x, int sy);
void OnSettingsPageClick(HWND hwnd, int x, int y);
LRESULT OnPanelLButtonDown(HWND hwnd, LPARAM lp);
LRESULT OnPanelWheel(HWND hwnd, WPARAM wp, LPARAM lp);
RectF MenuHdrRowRect(int H);
RectF MenuHdrMinusRect(int H);
RectF MenuHdrPlusRect(int H);
RectF MenuHdrValueRect(int H);
bool  MenuHdrVisible();
void  MenuHdrStep(int delta);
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
// 内联重命名编辑框：rowScreen = 下拉列表对应行在屏幕坐标下的矩形，窗口精确贴合该行原地编辑。
// 返回 true=确认（Enter 或失焦提交）；outResult 为空表示恢复默认。
// 不在编辑框内落盘（避免模态循环期间容器重分配导致引用悬空），由调用方按 key 读写注册表。
bool ShowRenameDialog(HWND owner, const RECT& rowScreen, const std::wstring& origName,
                      const std::wstring& curDisplay, std::wstring& outResult);
// 下拉行右键的自绘圆角浮层菜单：返回 1=重命名 2=恢复默认 0=取消。
// hasCustom=当前显示器是否有自定义名（决定「恢复默认名称」是否可用）。
int ShowMonitorContextMenu(HWND owner, POINT screenPt, bool hasCustom);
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
bool BadgeBelow(HWND a, HWND b);       // a 是否被 b 压在下面（不是「a 在上」）
void BadgeInvalidate();
void BadgeMouseHookSync();           // 让低级鼠标钩子「贴片可见时才存在」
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
void TriggerUpdateCheck(bool force);
void OpenUpdatePage();
LRESULT CALLBACK MouseLL(int code, WPARAM wp, LPARAM lp);
void CALLBACK WinEventProc(HWINEVENTHOOK, DWORD ev, HWND hwnd, LONG, LONG, DWORD, DWORD);
void RampPost(int pct);
void AutoRampTick();
void StartAutoRamp(int from, int to, int ticks);
void ApplyAutoBrightness();
LRESULT OnMsgRawInput(HWND hwnd, LPARAM lp);
void RawMouseZoneTick();           // 鼠标 Raw Input 按需装卸：只在光标处于任务栏区域时注册
void OnMsgWlCal(WPARAM wp);
void OnMsgTimer(HWND hwnd, WPARAM wp);
void OnMsgUpdate(WPARAM wp, LPARAM lp);
void OnMsgUpdateResult(LPARAM lp, bool ok);
void OnMsgDisplayChange(HWND hwnd, UINT msg, WPARAM wp);
void OnMsgClose();
LRESULT CALLBACK MsgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
void RegisterClasses();
void WriterStart();
void WriterStop();
void JoinNameThreadForExit();    // 退出前 join 异步 EDID 名称线程：joinable 的 std::thread 静态析构会 std::terminate
void WriterClearSick();
