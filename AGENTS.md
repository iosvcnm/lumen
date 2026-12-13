# AGENTS.md — lumen 开发规范（给后续 AI 协作）

lumen 是一个纯原生 Win32 的多显示器亮度工具：C++17 + GDI+ + DDC/CI + WMI，无第三方运行时，产物是**单个 `lumen.exe`**。

## 动手前先读

- **必读**：`docs/architecture-notes.md` —— 写入管线、HDR/SDR 通路、窗口模型、踩坑清单。改任何亮度/显示相关代码前读它。
- **按需查阅**（不要每次改 bug 都通读，省上下文）：
  - `docs/CHANGES-since-1.5.2.md` —— 最近一版的实现逻辑与已知限制。
  - `docs/RELEASE-SUMMARY.md` —— 版本演进与破坏性变更；只在需要确认「某个行为是不是故意的」时看。

历史文档中的 `lumen.cpp:NNNN` 行号已随源码拆分失效，不要再引用行号；按下方硬约束里标注的函数名直接 grep。

## 代码结构

| 文件 | 职责 |
| --- | --- |
| `src/lumen.h` | 全局状态、`Mon`/调色板结构、字符串表、布局常量、全部函数原型 |
| `src/main.cpp` | 入口、消息循环、广播窗口、更新检查、熄屏输入轮询、退出清理 |
| `src/monitors.cpp` | 显示器枚举、WMI/DDC、HDR、SDR 白电平、遮罩、**Writer 线程**、熄屏 |
| `src/config.cpp` | 注册表、热键注册/录制、静止降暗、自启 |
| `src/panel.cpp` | 主面板：旋钮、菜单、命中、ULW 呈现与缓存 |
| `src/settings.cpp` | 设置页/校准页：布局、滚动、控件命中 |
| `src/draw.cpp` | GDI+ 绘制：新拟物、图标、字标、卡片 |
| `src/theme.cpp` | 双主题色板、系统深浅色 |
| `src/strings.cpp` | 多语言运行时查表（`tr` / `ApplyLang`），语言偏好与内容缓存失效 |
| `src/badge.cpp` | 任务栏贴片与悬停读数 |
| `src/osd.cpp` | 亮度 OSD 绘制 |
| `src/globals.cpp` | 全局变量与常量定义（语言、贴片、OSD、主窗口状态） |
| `tools/` | 验证用小程序（VCP、EDID、模拟输入、截图比对、资源占用），不参与主程序构建 |

## 构建与运行

```bat
rem 需要 MinGW-w64 的 g++ 与 windres 在 PATH
build.bat
```

- 若 `g++` / `windres` 不在当前终端 PATH：先探测本机工具链（如 scoop 的 `C:\Users\<user>\scoop\apps\mingw\current\bin`、`C:\msys64\mingw64\bin`、`C:\w64devkit\bin`），**只在当前会话临时注入 PATH**（`export PATH="/c/...:$PATH"`），不要改 `build.bat` 或系统环境变量。
- 编译命令带 `-Wall -Wextra`，**必须零警告**再交付。
- 部署/测试前先 `taskkill //IM lumen.exe //F`，否则 exe 被占用，编译产物覆盖失败。
- 命令行：`--show`（启动即开面板）、`--settings`（直接进设置页）、`--diag`（复制诊断到剪贴板后退出）。
- 部署到运行副本（如 `D:\Tb\lumen.exe`）前**先备份旧文件，并等用户确认**。

### tools/ 使用边界

- **只读/低风险**：`edidprobe`、`dumpicon`、`resmon`、`diffbmp`（读图比对）。`probe` 默认只读，带 `set <pct>` 参数会真实写亮度。
- **会真实改状态或模拟输入**：`vcp`（写 VCP，含 0xD6 电源）、`key`/`keyprobe`/`hk`/`mclick`/`osdtool`/`snap`（`SendInput`）、`movepanel`（移动面板）、`toggle`/`ui`/`sclick`/`wheel2`（向 lumen 窗口发消息，会触发亮度调节或假点击）。
- 判断标准：源码里出现 `SendInput`、`SetMonitorBrightness`、`SetVCPFeature`、`SetWindowPos` 或向 `LumenMsgWnd` 发消息，就属于第二类。
- 运行第二类前**先告知用户并确认**；测试结束把亮度、熄屏状态、面板/OSD 位置恢复原状。

## 硬约束（违反会直接引入已修过的 bug）

1. **UI 线程不做阻塞操作**。DDC、WMI、`CreateDCW`、gamma 写入一律在 Writer 线程或显式预热阶段完成；UI 线程只投递 `Post(pct)`（`src/monitors.cpp` 的 `Writer::Run` / `WriteOne`）。
2. **所有亮度写入走 `Post` / `g_writer.Post`**。不要绕过队列直接写 VCP 或 LUT；多屏操作必须合并成一次投递（`Writer::Post` 是覆盖式，逐台发会丢任务）。
3. **绘制与命中共用同一套矩形函数**。新增控件时同时改 `RefreshSetLayout` / `SetRowY` 一类的几何函数（`src/settings.cpp`）与 `OnSettingsPageClick` 的命中判断，禁止两处各算一套。
4. **字符串只加在 `LUMEN_STRINGS` 表**（`src/lumen.h`，key / 中文 / English 三列同源生成），运行时经 `tr()` 查表（`src/strings.cpp`）。禁止硬编码中英文，禁止两个数组分别手写。
5. **分层窗口用 ULW + alpha**，不要用 `SetWindowRgn` 做圆角；每帧先清成全透明再叠内容（`PresentPanel`，`src/panel.cpp`）。
6. **广播转发必须 `SendMessage`**（`src/main.cpp` 的 `RegisterClasses` 内广播转发 lambda）。`WM_SETTINGCHANGE` 是 sync-only，`PostMessage` 返回 1159 且静默失效。
7. **低级键盘钩子每次录制都重装**（`src/config.cpp` 的 `StartCapture` / `LowLevelKey`），不能复用旧句柄——钩子会被系统静默摘除，旧句柄永不触发。
8. **每屏持久化一律用 `m.key`**（`Mon::key`，设备接口路径），不要用 `dev`、显示序号或下拉索引；`dev` 只用于写入分流。内置面板的 `key` 恒为 `WMI`（走 DDC 通路时也是，`Scan` 里按 `InternalPanelGdi` 认出后归一），不要让它随 DDC 可读性变化——否则保存的选择会匹配不上。
9. **定时器使用 `TMR_*` 枚举 ID**（`src/lumen.h`），新增前先看周期表；按时间逻辑绝不能挂 16 ms 循环。
10. **`LoadConfig()` 读入即钳制**（`src/config.cpp`）。注册表可能被手改或由旧版本写坏，非法值不能进内存。
11. **不引入第三方依赖**。保持 C++17 + Win32 + GDI+，静态链接，单 exe。
12. **HDR 相关分支必须覆盖开/关两态**；不要用 `advancedColorSupported` 判断 HDR，只看 `activeColorMode`（`RefreshHdrFlags`，`src/monitors.cpp`）。
13. **低级鼠标钩子只在贴片可见期间存在**（`BadgeMouseHookSync`，`src/badge.cpp`，随 `g_badgeShown` 装卸）。钩子装着时系统里每个鼠标事件都要先进 lumen 的界面线程，而贴片默认关闭——不要在启动时无条件 `SetWindowsHookExW(WH_MOUSE_LL, …)`。
14. **鼠标 Raw Input 只在光标位于任务栏区域时注册**（`RawMouseZoneTick`，`src/main.cpp`，`TMR_RAWZONE` 100ms）。不要在 `AddTray` 里给鼠标设备挂 `RIDEV_INPUTSINK` 常驻——那样系统里每个鼠标事件（含移动）都会唤醒界面线程。

## 改动后的自查清单

- [ ] `build.bat` 零警告
- [ ] HDR 开、关两种状态各测一次亮度增减与还原
- [ ] 内置屏 + 外接屏同时存在时行为正确
- [ ] 100% 与 150% DPI 下面板/设置页布局与命中一致
- [ ] 退出后无残留进程，gamma 与 SDR 白电平已还原，遮罩已销毁
- [ ] 设置页折叠/滚动后没有残留命中区、没有控件错位
- [ ] 新增注册表键有默认值与范围校验；旧键不迁移也不崩
- [ ] 若改了用户可见行为，同步 README 的交互/配置表，并在 `docs/CHANGES-*.md` 记一条

## 工作方式

- **不主动 `git commit` / `git push`**，除非用户明确要求。改动完成先给摘要与 `git status`。
- **文档随代码走**：改写入管线/HDR/SDR/熄屏/渲染缓存等核心机制时，同步更新 `docs/architecture-notes.md` 对应小节；只改用户可见行为则更新 README 与 `docs/CHANGES-*.md`。
- 不删除 `.zcode/` 下的历史文件、不动用户的 sqlite 数据库。
- 测试会真实改变用户屏幕亮度与 `HKCU\Software\lumen`：优先用 `--diag` 和只读工具做旁路验证；会用 `SendInput`/写 VCP 的工具先确认（见「tools/ 使用边界」），测试结束恢复原状。
- 注释保持现有风格：中文、解释「为什么」而不是复述代码；复杂取舍写清失败模式。
- 大改前先说明方案与影响面；小修直接做，做完给结论。

## 常见坑速查

| 现象 | 先查 |
| --- | --- |
| 调了没反应 | 是否绕过 Writer 队列；是否处于熄屏/冷却期 |
| 面板显示成功但屏没变 | DDC 假成功，读回校验是否存在（`WriteOne`） |
| HDR 下调不暗 | 是否走了 SDR 白电平（`SdrWhiteDim`）；`GammaDim` 三态；锚点是否漂移 |
| 切 HDR 后屏变「不可控」 | 3 s 切换窗口逻辑与 `TMR_RESCAN`（`Scan`） |
| 设置页点击错位 | 绘制/命中是否共用 rect；内容层 blit 源宽是否用了物理宽（`PresentPanel`） |
| 主题切换无效 | 广播窗是否 `SendMessage` |
| 退出卡死/残留进程 | 清理段是否阻塞在 DDC/GDI；退出看门狗是否还在 |
| 内存/CPU 偏高 | 静态层缓存是否失效；是否每帧重采样或整页重绘 |

更完整的「症状 → 根因 → 正确做法」见 `docs/architecture-notes.md` 第 11 节。