# lumen 架构笔记

面向维护者和后续 AI 协作的长期技术档案。**这里只记「为什么这么做」和「不能碰的坑」**；每个版本改了什么、怎么发布，看 `docs/CHANGES-*.md` 与 `docs/RELEASE-*.md`。

> 适用版本：v1.5.3 开发线（快照 2026-12-10）。与代码不一致时**以代码为准**，并回来更新对应小节。

> 源码已从单文件拆分为 `src/*.cpp` + `src/lumen.h`。历史文档里的 `lumen.cpp:NNNN` 行号全部失效，不要引用行号，用函数名定位。

## 1. 进程与窗口模型

- **单实例**：`CreateMutexW("lumen.single.instance")` + `FindWindowW(kMsgClass)`。第二个实例不报错，只向已有实例投递 `WM_SHOW` 后退出（再次双击 exe = 弹面板）。
- **`g_msg` 是 message-only 窗口**，作为热键、托盘回调、定时器的宿主。它收不到系统广播，因此另有一个隐藏的顶层窗口 `kBcastClass` 专门接收 `WM_POWERBROADCAST` / `WM_DISPLAYCHANGE` / `WM_SETTINGCHANGE` / 屏保广播，再转给 `g_msg`。
- **面板按需创建，关闭即销毁**，常驻的只有消息窗口、托盘、可选的任务栏贴片。这是「零打扰」和低常驻内存的基础。
- 窗口类清单：

| 类名 | 形态 | 用途 |
| --- | --- | --- |
| `LumenMsgWnd` | message-only | 热键/托盘/定时器宿主 |
| `LumenBcastWnd` | 顶层隐藏 | 接收系统广播并转发 |
| `LumenPanelWnd` | 分层（ULW） | 主面板 / 设置页 / 校准页 |
| `LumenOsdWnd` | 分层、无激活 | 亮度 OSD，可拖动、位置记忆 |
| `LumenBadgeWnd` | 分层、跟随任务栏 | 任务栏日/夜贴片 |
| `LumenBadgeInfoWnd` | 分层、鼠标穿透 | 贴片悬停读数 |
| `LumenDimWnd` | 分层、点击穿透、置顶 | 软件调光黑遮罩 |

## 2. 显示器数据模型

`Mon` 里同时存在三个标识，职责严格区分：

| 字段 | 含义 | 用途 |
| --- | --- | --- |
| `dev` | DDC 屏为 `\\.\DISPLAYn`；内置屏为伪名 `WMI` | **写入分流**：决定走 DDC 还是 WMI |
| `gdiDev` | 真实 GDI 设备名 | 建 DC、gamma LUT |
| `key` | 显示器设备接口路径（含 EDID 硬件 ID） | **持久化主键**，跨重启/换接口稳定 |

铁律：所有按屏持久化的键（`Last_`、`SdrAnchor_`、`SdrLast_`、`Off_`）必须用 `m.key`，不能用 `dev` 或下拉框索引。`SelMonitor` 存的也是 key，启动时用 `MatchSavedSelection()` 反查。

内置面板只有一个身份：`key` 恒为 `WMI`、名字恒为「内置显示屏」，不论这一次扫描决定它走 DDC 还是 WMI 写入（`Scan()` 用 `InternalPanelGdi()`——输出接口类型为嵌入式——认出内置面板的 DDC 条目后把 key 归一）。历史上它按 DDC 读不读得到在两种身份之间切换（`MONITOR\…`/「通用外接显示器 N」 ↔ `WMI`/「内置显示屏」），显示变化后的 3 秒切换窗口里又被强制当成 DDC 可用：保存的选择匹配不上、贴片读数变成「全部显示器 (N 台)」，数值还会取到另一份 `Last_`。

`g_mons` / `g_sel` / `g_val` 是唯一真相；面板、OSD、贴片都从这份状态取数，贴片不单独缓存亮度（`BadgeInvalidate()` 跟手刷新）。

显示器友好名是异步到的：`RefreshNamesAsync()` 在后台线程查 WMI `WmiMonitorID`，结果按 `dev` 名缓存（`g_nm.names`），投递 `WM_NAMES` → `ApplyNames()`。触发点由 `RefreshNamesIfNeeded()` 统一管——启动首扫后、开机自启的补扫、每次重扫描、每次显示变化之后都会按需取一次；**不能只在打开面板时取**，否则启动后、切分辨率/睡眠唤醒后，贴片读数和 OSD 里的名字一直是占位名（「显示器 1/2」）或旧映射。取名线程自己初始化 COM；没取到时 `WM_NAMES` 带 `wParam=1` 把 `g_namesDone` 清回去，留给下一次触发重试。

## 3. 亮度写入管线（核心）

```
热键 / 滚轮 / 面板 / 定时 / 唤醒 ─→ Post(pct) ─→ Writer 线程 ─→ WriteOne(dev, pct)
                                                      ├─ HDR 且 SDR 可写 → SdrWhiteDim（+ WM_DIM 遮罩）
                                                      ├─ 软件调光回退   → gamma LUT（读回校验）+ WM_DIM
                                                      ├─ 内置屏        → WMI（原生 → PowerShell 兜底）
                                                      └─ 硬件背光      → DDC/CI（读回校验）
```

### 3.1 队列与看门狗

- `Writer::Post()` 是**覆盖式**：新的调节直接替换未处理的 jobs。拖动时每秒几十次更新不会排长队，只写最后一个值。
- 批次间节流 `max(16, DdcDelay)` ms。
- 单批写入放独立线程，主循环最多等 **4 s**（80 × 50 ms）。超时即放弃该批并把 `sickUntil` 推后 **8 s**；冷却期内不丢任务，挂起 200 ms 复查，冷却结束自动补写。
- 超时的那条子线程可能永久卡在驱动里，这是已知的、被迫接受的代价——宁可泄漏一个线程，也不能让亮度功能整体停摆。
- 多屏还原/重放必须**合并成一次** `Post`：逐台投递会被覆盖式队列吃掉，只剩最后一台（v1.5.2 修过的真实故障）。

### 3.2 假成功校验

部分固件（Redmi 某型号等）在非标准显示模式下会静默丢弃 DDC 写入，API 却返回成功。因此 DDC 写入后**读回比对**，容差 ±1；不符则 50 ms 后重试一次；仍不符判定失败，并进入 5 s 校验冷却（`g_verifyDeadUntil`），避免每次调节都付双倍开销。

### 3.3 通路优先级

1. **SDR 白电平**（仅 HDR 开启且显示器支持）：画质无损，0–100% 全段有效。
2. **gamma LUT + 黑遮罩**：HDR 下 DDC 被锁时的回退。`ComputeDim()` 在 10% 处有拐点：10% 以上只压 gamma；10% 以下 gamma 锁在 10% 对应系数，剩余亮度交给遮罩，最低透光约 6%。
3. **DDC/CI**：非软件调光模式下的常规硬件背光。
4. **WMI**：内置屏专用。原生 `ExecMethod` 约 9 ms；失败一次即永久降级到 PowerShell CIM 通路（约 400 ms/次），直到进程重启。

`gammaDead`：gamma 写入连续两次读回不符，说明该环境 LUT 不生效，转为**全区间遮罩**（不动 LUT）。进入软件调光时必须清零该标志，否则会继承旧锁存直接落到全黑遮罩。

### 3.4 为什么 gamma 在 Writer 线程同步写

HDR 下 GDI 调用可能很慢甚至卡住。放到子线程会造成写入错序（后一次调节被前一次覆盖），不如在 Writer 线程里顺序同步写，配合看门狗兜底。

### 3.5 黑遮罩

`LumenDimWnd`：`WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW`，alpha = `255 × min(94, dim) / 100`。创建/更新后立刻 `SetWindowPos(w, g_hwnd, …)` 垫到面板之下，保证面板和 OSD 不被遮罩压暗。显示器拔出由 `OverlayPrune()` 清理。

## 4. HDR

### 4.1 检测

用 `DisplayConfigGetDeviceInfo(GET_ADVANCED_COLOR_INFO_2)`，**只认 `activeColorMode`**：0 = SDR、1 = WCG（广色域）、2 = HDR。不要用 `advancedColorSupported`/其他位判断——WCG 屏会被误判成 HDR。内置屏的路径信息要按设备名反查（`RefreshHdrFlags`）。

### 4.2 真 SDR 调光（未公开 API）

- 读：`DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL`（type 11）。
- 写：`DisplayConfigSetDeviceInfo(type = 0xFFFFFFEE)`，结构 `{header; UINT SDRWhiteLevel; UCHAR finalValue}`。
- 换算：`raw = nits × 1000 / 80`，读回 `nits = raw × 80 / 1000`。范围 80–480 nit，按 4 nit 步进取整（与系统滑条一致）。
- `finalValue = 0` 用于拖动中（不持久化），松手写 1。
- 不需要管理员，不写系统注册表。HDR 关闭时 SET 返回失败（不支持）——**Windows 会记住最后写入值**，所以锚点必须持久化。

### 4.3 锚点语义

- `SdrAnchor_<key>`：该屏 100% 对应的白电平（尼特）。
- `SdrLast_<key>`：我们上次写入的原始值。
- 接管时：当前值 == `SdrLast_` → 用户没动滑条，沿用 `SdrAnchor_`；否则视为用户自己拖了系统滑条，以当前值为新锚点。
- 用户拖系统「SDR 内容亮度」滑条后（`SyncSdrAnchors`）：采纳新锚点、该屏 `pct = 100`，然后**必须 `RestoreBrightness(true)` 重放一次**。白电平已是用户拖到的值，但遮罩/gamma 还停在旧百分比，不重放就是「滑条拉亮了，画面仍被遮罩压暗」。

### 4.4 触底两段式

```
floorPct = max(1, 80 * 100 / anchor)      // anchor × pct = 80 nit 的档位
pct >= floorPct : nits = anchor × pct，dim = 0
pct <  floorPct : nits = 80，dim = 100 - pct × 100 / floorPct
```

`pct == floorPct` 处两侧连续（dim = 0）。`dim` 交给 `WM_DIM` → `OverlayApply`。

### 4.5 HDR 自动接管

HDR 下 DDC 写入失败且模式为「HDR 自动」（`GammaDim == 2`）时，Writer 置 `g_gammaEngaged = true`（**仅运行时，不落盘**），清 `gammaDead` 与冷却，重放本批并弹 `WM_AUTOGAMMA` 托盘提示。HDR 关闭由 `TMR_HDR_POLL` 自动回退。

不做「等 DDC 写失败再接管」：部分固件会假成功，等于永远不接管。

### 4.6 系统 HDR 开关

`DISPLAYCONFIG_DEVICE_INFO_SET_ADVANCED_COLOR_STATE`（未公开 type 12），结构 `{header; UINT32 value}`，bit0 = 启用。切换期间 `g_hdrSwitching` 锁定防连点，`TMR_RESCAN` 完成后解除并重建锚点。内置屏/不支持 HDR 的屏必须置灰。

## 5. 熄屏与恢复

- **默认走系统广播** `SC_MONITORPOWER=2`（Windows 待机同款 DPMS，对显示器零风险）。
- DDC `0xD6=5` 收进设置页「精确熄屏」开关，默认关。命中 KTC/MStar 黑名单（EDID 厂商 `SKG`）时先弹系统确认框，默认「否」，取消即回退系统广播。原因：部分固件写 `0xD6` 会**永久损坏 OSD**（issue #6），黑名单持续收集。
- 熄屏前记录每屏亮度快照；`gammaDim` 模式下快照取 `Last_<key>`（UI 值），不取被锁的 DDC 回读。
- 防误触：记录熄屏瞬间的 `GetLastInputInfo` 作为基线；熄屏后 **3 秒**内的输入一律不算「用户回来了」——按钮点击本身也是输入（当前实现是 3 s，旧版曾用 800 ms）。
- 恢复：`TMR_SCREENOFF` 150 ms 轮询任意输入 → `RestoreFromScreenOff()`：`0xD6=1` 点亮，350 ms 后再点一次（部分固件需要二次点亮），然后逐台 `g_writer.Post` 回放快照。`g_restoring` 原子标志防重入。
- **退出时若仍在熄屏**：先点亮并广播恢复，再退出，避免把屏幕留在黑屏状态。

## 6. 输入与热键

- 三个 `RegisterHotKey` 槽位；录制用 `WH_KEYBOARD_LL` 观察钩子。
- **每次开始录制都无条件重装钩子**。低级钩子被系统静默摘除后（UI 线程忙导致回调超时），旧句柄仍在但永不触发；复用「死钩子」会让 Alt 组合录不进去。
- 必须包含 Ctrl 或 Alt；Esc 取消并解绑（`UnbindHotkey` 释放系统热键）；组合被占用时保留旧值并提示。
- 录制结果延迟 220 ms 落盘（`TMR_PEND_HOTKEY`），避开热键回调上下文里直接注册。
- 托盘滚轮改 **Raw Input**：Win11 不再向托盘回调转发 `WM_MOUSEWHEEL`。
- 键盘亮度键走 Consumer Usage `0x6F/0x70`（Raw Input，160 ms 防抖），默认关。
- 低级鼠标钩子**只在贴片可见期间存在**（`BadgeMouseHookSync`，随 `g_badgeShown` 装卸），仅用于吞掉贴片区域的点击——钩子装着时系统里每个鼠标事件都要先进本线程，所以不能常驻；任何临时钩子用完必须卸载。
- **鼠标 Raw Input 按需注册**（`RawMouseZoneTick`，`TMR_RAWZONE` 100ms）：`RIDEV_INPUTSINK` 挂着的时候系统里每个鼠标事件（移动也算，约 17µs/次）都会唤醒界面线程，而它只服务于托盘图标/贴片上的滚轮——所以只在光标处于任务栏及其上方 96 逻辑像素内时注册；点「^」弹出的折叠面板打开时，面板本身的矩形也算在内（面板比任务栏顶边高，不够的话图标收起的用户在面板里滚轮会没反应）。键盘与 Consumer Control 的注册仍在 `AddTray` 常驻。

## 7. 定时器纪律

| 定时器 | 周期 | 说明 |
| --- | --- | --- |
| `TMR_AUTO` | 60 s | 定时昼夜亮度 |
| `TMR_HDR_POLL` | 3 s | HDR 状态轮询、锚点跟随 |
| `TMR_IDLE` | 1 s | 静止自动降暗巡检 |
| `TMR_SCREENOFF` | 150 ms | 熄屏后输入轮询 |
| `TMR_WAKE_REPLAY` | 700 ms | 唤醒/屏保退出后延迟重放 |
| `TMR_RESCAN` | 3.5 s | 显示变化后补扫，修正可控性 |
| `TMR_FAST` | 16 ms | 贴片跟随任务栏 |
| `TMR_RAWZONE` | 100 ms | 光标是否在任务栏区域 → 鼠标 Raw Input 按需装卸 |
| `TMR_SCROLL_ANIM` | 16 ms | 子页滚动缓动 |
| `TMR_OSD_AUTOHIDE` | 1.4 s | OSD 自动隐藏 |

- **降暗巡检绝不能挂 16 ms**：v1.5.0 曾把它当 16 ms 循环计，结果「分钟」被当成帧数，行为完全错乱。凡是「按时间」的逻辑先确认定时器周期。
- 显示模式切换后有 3 s 窗口（`g_dispChangeTick`）：期间不做阻塞式 DDC 回读，按可调处理，避免把屏误判成不可控、把面板冻住；3.5 s 后 `TMR_RESCAN` 用真实状态修正。gamma 写入在切换后 2.5 s 内也跳过。

## 8. 渲染与布局

- 逻辑坐标固定 400×570；绘制缩放 `k = dpi/96 × UI_SCALE`（`UI_SCALE = 0.86`）。
- 设置页排版规格按「100% DPI 屏幕像素」写，统一 `SU(px) = px / UI_SCALE` 换算；字号再乘 `g_fontScale`（`SFS`）。
- **静态层缓存**（主面板）：背景/底座/轨道槽/旋钮/图标只在 DPI、主题、尺寸变化时重建。重建时用 2× 超采样再降采样，每帧仍 1:1 贴回——每帧降采样会让拖拽 CPU 翻数倍。
- **内容层缓存**（设置/校准页）：chrome 与 content 分开缓存，滚动只改 blit 源坐标，不重绘。
- **绘制与命中必须共用同一套 rect 函数**（`SetHeaderRect`、`SetRowY`、`RefreshSetLayout` 等）。历史上两处各算一套，出现过「看着能点却没反应」和「折叠组残留命中区吞掉下移组点击」。
- 设置页折叠状态存 `SetFold`，bit0..4 对应五个分组（1 = 展开）。折叠改变页高后必须 `PlacePanel()` 重新定位，否则底部锚点会漂。
- 分层窗口（ULW）每帧先 `Clear(全透明)` 再叠内容，否则圆角外沿会残留上一帧像素。面板圆角靠 alpha 抗锯齿，**不要退回 `SetWindowRgn` 硬边**。

## 9. 配置与持久化

全部在 `HKCU\Software\lumen`，读写只经 `RegGet/RegPut/RegGetStr/RegPutStr`（删除字符串值用 `RegDelStr`）。`LoadConfig()` 读入即钳制范围——注册表可能被手改或被旧版本写坏，不能让非法值进内存。

| 类别 | 键 |
| --- | --- |
| 每屏状态 | `Last_<key>`、`SdrAnchor_<key>`、`SdrLast_<key>`、`Off_<key>`、`Name_<key>`（自定义显示名，REG_SZ，空则删除即恢复默认） |
| 调光 | `GammaDim`（0 关 / 1 始终 / 2 HDR 自动，默认 2）、`DdcDelay`、`Step`、`DdcScreenOff` |
| 定时/降暗 | `AutoBrightness`、`AutoStartH`、`AutoEndH`、`DayPct`、`NightPct`、`IdleDim`、`IdleDimMin`、`IdleDimPct` |
| 外观 | `ThemeMode`、`LangPref`、`FontPct`、`SetFold` |
| 位置 | `PanelX/PanelY`、`OsdX/OsdY`、`SelMonitor`（存 key） |
| 输入 | `HotUp*/HotDown*/HotShow*`、`WheelTray`、`WheelPanel`、`KeyBright` |
| 其他 | `Autostart`、`TaskbarBadge` |

- `OsdX/OsdY`、`PanelX/PanelY` 允许为负（副屏在主屏左侧）；`-1` 表示「未拖过」，用默认位置。记忆位置在恢复时要 clamp 进当前 `SafeWorkArea`，防拔屏/改分辨率后跑到屏幕外。
- 调光百分比语义：**相对当前 SDR 白电平锚点的调暗比例**，不是绝对背光。升级时同一数字观感可能不同，属于已知语义变更。
- **智能降暗的基准同步（issue #15 教训）**：`g_dimBase`（降暗前应有亮度）必须与 `g_val` 保持三处同步——
  `IdleDimTick` 压暗态巡检的「基准被改」分支、`Post()` 用户手动分支、以及恢复分支自身。恢复分支
  `StartAutoRamp(g_val, g_dimBase, 10)` **无条件发起**（旧行为在基准失配窗口里会整体跳过恢复，亮度死在暗态）。
  刚退出降暗（`g_idleExitTick` 起 6s 内）遇上 HDR 状态刷新（`TMR_HDR_POLL`）→ 挂 `TMR_WAKE_REPLAY` 补一次
  强制重放（锚点/通路重建可能吞掉恢复写入且无重试）；重放 handler 前置 `g_idleDimmed || g_screenOff`
  防护，避免覆盖压暗值或熄屏快照。回归步骤见 `tests/idle-dim-manual.md`。
- **基准不能被 ramp 自身污染（issue #15 v1.6.3 仍复现的根因，2027-01-02 二次修复）**：仅做上面三处「同步」
  不够——同步逻辑会把**降暗/恢复 ramp 自己的中间值**也当成「用户改了基准」写回 `g_dimBase`，降暗到底后基准
  退化成压暗值，恢复时 `StartAutoRamp` 变成 `from==to` 空转，硬件永远不动。两个污染入口，必须都堵：
  ① `Post()` 通过 `BrightnessWriteKind` 区分 `User` / `Ramp` / `Replay`，只有用户手动调节才同步基准；
  ② `IdleDimTick` 的「基准被改 → 重新压暗」分支加 `!g_autoRamp` 守卫——ramp 运行期间
  `g_val != g_dimTarget` 是 ramp 的正常中间态而非外部改基准，此时基准已在启动时锁定，不应重新压暗。
  HDR/软件调光切换的通路重放使用 `Replay`，既不更新恢复基准也不写入 `Last_`；不能靠 `g_autoRamp`
  判断一次写入是否来自用户。`SyncIdleDimBase` / `PersistBrightnessWrite` 由 `tests/logic.cpp` 覆盖。
  验证判据（dbglisten 日志）：降暗收尾 `RAMP finish base` 必须等于降暗启动的 base（真基准），恢复
  `RESTORE start ramp from X to Y` 的 Y 必须是真基准而非压暗值。修前实测 base 被污染成中间值（55→13），
  修后 base 全程锁定 55、恢复 `from 11 to 55` 正常回升。
- **手柄活跃并入空闲判定（issue #15 追加，2027-01-02）**：`GetLastInputInfo` 只统计键鼠，XInput 手柄
  （Xbox / 盖世小鸡等接收器模式）既不产生键鼠输入也不产生 Raw Input，纯手柄操作会被误判为空闲而降暗。
  修法：`IdleDimTick` 每秒用 `XInputPadActive()` 轮询最多 4 个 XInput 手柄，把「有意义输入」（任意按键
  按下 / 摇杆超死区 ±10000 / 扳机超阈值 40）视作活跃，与键鼠 `dwTime` 合并成单一活跃时间戳
  `g_idleActivityTick`（取较新者）。手柄活跃既能阻止降暗触发，也能像键鼠一样触发已降暗的恢复。
  动态加载 `xinput9_1_0.dll`（回退 1_4 / 1_3），不引入链接依赖；DLL 缺失或无手柄时返回 false，
  行为退化为纯键鼠判定；无手柄探测已验证，真手柄活跃与恢复仍需实机回归。
  轮询仅在静止降暗开启时进行（每秒一次），时间戳合并使用回绕安全的差值比较。
- **启动与唤醒必须重置空闲计时**：`IdleDimRestartTimer()` 用于进程启动、睡眠/屏保退出与手动熄屏唤醒；
  不只清 `g_idleDimmed`，还要重置手柄时间戳及 `g_idleResumeTick`。否则强杀后启动虽然恢复 `Last_`，
  却继承上个进程的空闲时间，立即再次降暗。写入持久化只由 `BrightnessWriteKind` 与 `g_idleDimmed`
  决定，不再另设方向标记；WMI `ExecMethod` 返回对象存在时须检查方法 `ReturnValue`，不能只信 HRESULT。

## 10. 后台更新检查

- WinHTTP 请求 GitHub Releases，24 h 冷却；「关于」组展开后有版本行 + 「检查更新」按钮 + 持久状态行（已是最新 · 上次检查 / 发现新版本 → 前往更新），无更新时界面零变化。结果态持久保留不自动回落。
- 安全约束：只允许 `api.github.com`，且解析出的地址必须是公网 IP（`HostIsPublic`）。这是为了在代理/劫持环境下不把请求发到陌生地址。
- 手动触发：设置页「关于」组的「检查更新」按钮，绕过冷却；已知有新版时按钮变「前往更新」直接跳转。
- 启动静默检测发现新版本才弹托盘气泡（同一版本只提醒一次）；气泡被点击（`NIN_BALLOONUSERCLICK`）打开 releases 页，不做静默跳转。

### 10.1 更新线程的两步退出同步（0xC0000409 同族问题的防护）

同步 WinHTTP 无法保证被句柄关闭即时打断（部分内核等待段关闭后仍要等当前调用返回），因此退出不能只靠
「关句柄 + 短等待」——实测曾观察到 `HttpAbortAll` 后线程仍卡满等待超时（wait ret=0x102=WAIT_TIMEOUT），
靠 `ExitProcess` 兜底才退出。机制分两步，把「安全还原」与「赛跑防护」解耦：

1. **`OnMsgClose`（早）**：置 `g_exiting = true` → `HttpAbortAll()`：在 `SRWLOCK` 内取走全部在途
   `HINTERNET`（`HttpTrack` 登记 / `HttpUntrack` 注销，与线程收尾共用锁避免重复 CloseHandle）并
   `WinHttpCloseHandle`。多数时序下这会立即打断阻塞中的 Send/Receive（实测 8.3s 命中 TLS 握手段时
   线程即刻以错误返回）。
2. **`wWinMain` 末尾（晚）**：所有屏幕状态（gamma / SDR 白电平 / 熄屏 / 遮罩）已还原之后，才
   `WaitForSingleObject(g_updateTh, 2500)`。超时则 `ExitProcess(0)`——此时还原已完成，跳过静态析构
   不会留下暗屏或残留进程。日志打印返回码与耗时两个独立字段（`wait ret=0x… elapsed=… ms`），
   避免把 `WAIT_TIMEOUT(0x102=258)` 误读成毫秒数。

线程侧防漏网：`HttpTrack` 在锁内检查 `g_exiting`，已退出则拒绝登记并让调用方立即关闭自己的句柄退出——
覆盖「`WinHttpOpen` 成功之后、`HttpTrack` 之前被退出路径抢先」的窗口。`Report` 析构/发消息前检查
`g_exiting` 与 `IsWindow(g_msg)`，退出中不再向可能已销毁的窗口投递。

## 11. Win32 / 驱动踩坑清单

| 症状 | 根因 | 正确做法 |
| --- | --- | --- |
| 主题切换后界面不刷新 | `WM_SETTINGCHANGE` 是 sync-only，`PostMessage` 返回 1159 | 必须 `SendMessage`；广播窗与主窗口同线程，无死锁风险 |
| 收不到电源/显示变化广播 | message-only 窗口收不到广播 | 用隐藏顶层窗口转发 |
| 调完亮度进程像死了 | DDC API 无超时，卡死 Writer | 4 s 看门狗 + 8 s 冷却，冷却期挂起不丢 |
| 面板显示成功但屏幕没变 | 固件假成功 | 读回校验 ±1，失败重试一次，再失败报错 |
| HDR 下怎么调都不暗 | 固件锁 DDC 亮度 | 软件调光三态 + SDR 白电平优先 |
| HDR 关闭后白电平回不去 | SET 在 SDR 下不支持 | 锚点持久化，下次接管时按锚点还原 |
| 启动时卡几秒 | HDR 下 `CreateDCW` 阻塞 | 启动阶段在主线程预热每屏 DC |
| 面板圆角有硬边/锯齿 | `SetWindowRgn` 是二值裁剪 | 分层窗口 + alpha |
| 托盘滚轮在 Win11 失效 | explorer 不再转发 | Raw Input |
| 录制 Alt 组合无效 | 低级钩子被静默摘除 | 每次录制重装钩子 |
| 切 HDR/显示模式后「0 台可控」 | 切换窗口内 DDC 整体失联 | 3 s 内不阻塞回读，3.5 s 后重扫 |
| 内置屏出现两次 | 同时暴露 DDC 与 WMI | 按 EDID/key 去重 |
| gamma 调不动且越来越黑 | LUT 校验失败后死锁 | 连续两次失败转 `gammaDead` 全遮罩，进入软件调光时清零 |
| 设置页控件整体左偏 | 内容层 blit 源宽用了逻辑宽，多压一次 k（k²） | 源矩形用位图物理宽 `w`，`UnitPixel` |
| 滚动后顶部两行消失 | clip 固定在设备坐标，不随平移 | 滚动只改 blit 源坐标，不在平移前 `SetClip` |
| 多屏恢复只有最后一台生效 | 覆盖式队列被逐台投递 | 合并成一次 `Post` |
| 贴片在任务栏自动隐藏时抖动 | 位置更新太慢 | `TMR_FAST` 16 ms 跟随 |
| 点任务栏空白区后贴片被盖住且不恢复 | 置顶判断名实相反（`BadgeAbove` 实际返回「贴片在任务栏下面」），调用点多写了 `!`，任务栏压上来时重抬分支永不触发 | `BadgeBelow` + 条件不取反 + `HWND_TOPMOST`。不要改成「插到任务栏上方那个窗口后面」：任务栏上面紧挨着的通常是它自己的 tooltip，`hWndInsertAfter` 指向它会 `ERROR_ACCESS_DENIED` |
| 托盘图标收在折叠区时，停在「^」上滚轮也会调亮度 | `Shell_NotifyIconGetRect` 对收起的图标不报错，而是返回「^」按钮的矩形（所有收起的图标同一矩形），命中误判 | `IconRect` 末尾查 `HKCU\Control Panel\NotifyIconSettings\…\IsPromoted`（`TrayIconPromoted`，仅 Win11+），只有提升到任务栏或折叠面板打开时才算命中 |
| 友好名要等开一次面板才出现（启动后、显示变化后显示的是占位名） | 只在 `ShowPanel()` 里触发异步取名 | 所有扫描路径调 `RefreshNamesIfNeeded()`；`WM_NAMES` 里 `BadgeInvalidate()` |
| 贴片读数变成「全部显示器 (N 台)」且数值不对，开面板才恢复 | 内置面板在两种身份间切换（DDC 可读 → `MONITOR\…`/「通用外接显示器 N」，不可读 → `WMI`/「内置显示屏」），显示变化后的切换窗口里强制按 DDC 可用，保存的选择匹配不上 | 身份固定：`Scan()` 用 `InternalPanelGdi()` 认出内置面板的 DDC 条目后把 key 归一为 `WMI`；`ApplyNames` 与面板标签按 key 判内置 |
| 一启动选择就是「全部显示器」，开面板才变回保存的那块屏 | `wWinMain` 首扫后没有调 `MatchSavedSelection()`，`g_sel` 一直是 -1 | 首扫后立刻 `MatchSavedSelection()` + `SyncValToSelection()`；所有重扫描路径同样补上 |
| 托盘滚轮对着选中的屏滚，数值跳到各屏平均值附近 | `RestoreBrightness()` 结尾一律把 `g_val` 算成所有可控屏的平均值，而托盘滚轮按 `g_val` 加减 | `g_val` 只由 `SyncValToSelection()` 算：选中单屏取该屏值，「全部显示器」才取平均 |
| 拖面板时 CPU 飙高 | 每帧重采样静态层 | 静态层缓存 + 只在重建时 2× 超采样 |
| 退出后残留无界面进程 | 清理段卡在 DDC/GDI | 退出 3 s 看门狗 `TerminateProcess` |

## 12. 已知限制与待办

已知限制（短期内不打算消除）：

- SDR 白电平下限 80 nit、遮罩最深 94%（透光 6%），物理上到不了真 0。
- 内置屏只走 WMI，不参与 SDR 白电平与遮罩补暗。
- HDR 关闭期间 SET 不可用，还原依赖锚点；用户此时拖系统滑条，下次接管会采纳为新锚点。
- 部分程序忽略 `SetWindowRgn`/自行重置样式（与本项目 DDC 无关，但影响外部工具协作）。
- 绿色单 exe，无安装器、无签名；首发运行可能触发杀软启发式。

待办 / 需要持续收集：

- KTC/MStar（EDID `SKG`）黑名单扩充：issue #6 持续收集，新厂商命中要同时更新 `kOsdUnsafeVendors` 与 README 警告文案。
- 混合 HDR/SDR 多屏在「全部显示器」下的提示语义还可以更清楚（当前分「含 HDR 屏」与普通两态）。
- `docs/` 里的历史行号引用已失效；后续文档一律用函数名/文件名。
- 若继续拆分源文件，需同步更新本笔记的模块表和 `AGENTS.md` 的目录结构，避免再次出现「文档指向不存在的文件」。

## 13. 工具与验证口径

`tools/` 是按需编译的小程序（`g++ -std=c++17 -O2` 单文件即可），用于端到端验证而不是单元测试：

| 工具 | 用途 |
| --- | --- |
| `vcp` | 读写任意 VCP 码（0x10 亮度、0xD6 电源） |
| `edidprobe` | 读 EDID/厂商，确认黑名单 |
| `wmitest` / `wmi*` | 内置屏 WMI 通路验证 |
| `key` / `keyprobe` | 模拟按键、验证键盘亮度键 |
| `wheel2` / `mclick` / `sclick` | 模拟滚轮/点击，验证托盘与面板命中 |
| `shot` / `snap` / `diffbmp` | 截图与像素比对（透明度、遮罩 alpha） |
| `osdtool` / `movecur` | 定位/移动 OSD，验证拖拽与位置记忆 |
| `resmon` | 资源占用（`GetGuiResources` 口径） |
| `dbglisten` | 接收调试输出 |

验证硬要求：

- **HDR 开/关两种状态都要测**。很多问题只在其中一种状态出现（亮度锁、切换失联、还原失败）。
- 多屏（内置 + 外接）与 100%/150% DPI 都要覆盖；坐标一律按物理像素核对。
- 亮度类改动必须验证「点按钮 → 实际 VCP/白电平变化 → 读回一致」，不能只看面板数字。
- 退出路径要验证无残留进程、gamma 已还原、白电平已还原、遮罩已销毁。
